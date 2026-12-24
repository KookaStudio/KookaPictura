//! Worker-to-GUI handshakes for incremental PDF presentations.

use std::cell::RefCell;
use std::io;
use std::sync::atomic::{AtomicBool, AtomicU32, Ordering};
use std::sync::{mpsc, Arc};
use std::thread::JoinHandle;
use std::time::Duration;

use pictura_codec::pdf::{PdfEnv, PdfOptions, PdfPresentationOptions};
use pictura_core::Document;

use super::job::write_pages;

pub(super) enum Request {
    Estimate(usize),
    Admission(u64),
    Load(usize),
}

pub(super) enum Reply {
    Estimate(io::Result<[u64; 4]>),
    Admission(bool),
    Load(io::Result<Box<Document>>),
}

fn receive(
    requests: &mpsc::Sender<Request>,
    replies: &RefCell<mpsc::Receiver<Reply>>,
    cancelled: &AtomicBool,
    request: Request,
) -> io::Result<Reply> {
    requests
        .send(request)
        .map_err(|_| io::Error::other("PDF presentation source closed"))?;
    loop {
        if cancelled.load(Ordering::Acquire) {
            return Err(io::Error::new(
                io::ErrorKind::Interrupted,
                "PDF presentation cancelled",
            ));
        }
        match replies.borrow().recv_timeout(Duration::from_millis(50)) {
            Ok(reply) => return Ok(reply),
            Err(mpsc::RecvTimeoutError::Disconnected) => {
                return Err(io::Error::other("PDF presentation source closed"))
            }
            Err(mpsc::RecvTimeoutError::Timeout) => {}
        }
    }
}

pub(super) struct PdfPresentationWorker {
    cancelled: Arc<AtomicBool>,
    progress: Arc<AtomicU32>,
    current: Arc<AtomicU32>,
    requests: mpsc::Receiver<Request>,
    replies: mpsc::Sender<Reply>,
    worker: Option<JoinHandle<io::Result<()>>>,
}

impl PdfPresentationWorker {
    #[cfg(test)]
    pub(super) fn start(path: String, count: usize) -> Self {
        Self::start_sources(
            path,
            vec![String::new(); count],
            Vec::new(),
            pictura_codec::Policy::Preserve,
            None,
        )
    }

    pub(super) fn start_sources(
        path: String,
        sources: Vec<String>,
        protected_paths: Vec<String>,
        policy: pictura_codec::Policy,
        presentation: Option<PdfPresentationOptions>,
    ) -> Self {
        Self::start_sources_on(
            path,
            sources,
            protected_paths,
            policy,
            presentation,
            pictura_core::memory::governor(),
        )
    }

    fn start_sources_on(
        path: String,
        sources: Vec<String>,
        protected_paths: Vec<String>,
        policy: pictura_codec::Policy,
        presentation: Option<PdfPresentationOptions>,
        governor: &'static pictura_core::memory::Governor,
    ) -> Self {
        let cancelled = Arc::new(AtomicBool::new(false));
        let progress = Arc::new(AtomicU32::new(0));
        let current = Arc::new(AtomicU32::new(u32::MAX));
        let (request_tx, requests) = mpsc::channel();
        let (replies, reply_rx) = mpsc::channel();
        let worker_cancel = cancelled.clone();
        let worker_progress = progress.clone();
        let worker_current = current.clone();
        let worker = std::thread::spawn(move || {
            let jpeg = |_: &pictura_codec::pdf::JpegRequest<'_>| None;
            let now = std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .map(|time| time.as_secs() as i64)
                .unwrap_or_default();
            let env = PdfEnv {
                jpeg: &jpeg,
                now,
                entropy: pictura_codec::os_random(),
                title: String::new(),
                live_text: None,
                proof: None,
                editing_doc: None,
            };
            let count = sources.len();
            let protected_paths: Vec<String> = sources
                .iter()
                .chain(protected_paths.iter())
                .cloned()
                .collect();
            let protected = super::alias::ProtectedInputs::new(&protected_paths)?;
            let reply_rx = RefCell::new(reply_rx);
            let call = |request| receive(&request_tx, &reply_rx, &worker_cancel, request);
            let file_hold = RefCell::new(None::<pictura_core::memory::Reservation<'static>>);
            let page_hold = RefCell::new(None::<pictura_core::memory::Reservation<'static>>);
            let pending = RefCell::new(None::<(Vec<u8>, String)>);
            write_pages(
                &path,
                &protected,
                count,
                &PdfOptions::default(),
                presentation,
                &env,
                &worker_cancel,
                |index| {
                    worker_current.store(index as u32, Ordering::Release);
                    if sources[index].is_empty() {
                        return match call(Request::Estimate(index))? {
                            Reply::Estimate(result) => result,
                            _ => Err(io::Error::other("invalid PDF estimate response")),
                        };
                    }
                    let reserve = 2 * super::super::helpers::automate_raster::MAX_FILE_BYTES;
                    *file_hold.borrow_mut() = Some(
                        governor
                            .reserve(reserve, "PDF presentation input")
                            .map_err(io::Error::other)?,
                    );
                    let input = std::path::Path::new(&sources[index]);
                    let extension = input
                        .extension()
                        .and_then(|part| part.to_str())
                        .unwrap_or_default()
                        .to_owned();
                    let bytes = super::super::helpers::automate_raster::read(input)
                        .map_err(io::Error::other)?;
                    let (width, height) =
                        super::super::helpers::automate_raster::probe(&bytes, &extension)
                            .map_err(io::Error::other)?;
                    let pixels =
                        super::limits::dimensions(width, height).map_err(io::Error::other)?;
                    *pending.borrow_mut() = Some((bytes, extension));
                    Ok([
                        super::limits::page_bytes(pixels).map_err(io::Error::other)?,
                        0,
                        0,
                        0,
                    ])
                },
                |bytes| {
                    if !matches!(call(Request::Admission(bytes)), Ok(Reply::Admission(true))) {
                        return false;
                    }
                    match governor.reserve(bytes, "PDF presentation page") {
                        Ok(reservation) => {
                            *page_hold.borrow_mut() = Some(reservation);
                            true
                        }
                        Err(_) => false,
                    }
                },
                |index| {
                    let document = if sources[index].is_empty() {
                        match call(Request::Load(index))? {
                            Reply::Load(result) => *result?,
                            _ => return Err(io::Error::other("invalid PDF source response")),
                        }
                    } else {
                        let (bytes, extension) = pending
                            .borrow_mut()
                            .take()
                            .ok_or_else(|| io::Error::other("PDF input is unavailable"))?;
                        super::sources::decode_bytes_after_admission(&bytes, &extension, policy)?
                    };
                    super::sources::composite_after_admission(document)
                },
                |completed| {
                    page_hold.borrow_mut().take();
                    file_hold.borrow_mut().take();
                    worker_progress.store(
                        (completed as u64 * 1000 / count as u64) as u32,
                        Ordering::Release,
                    );
                },
            )
        });
        Self {
            cancelled,
            progress,
            current,
            requests,
            replies,
            worker: Some(worker),
        }
    }

    pub(super) fn running(&self) -> bool {
        self.worker.as_ref().is_some_and(|job| !job.is_finished())
    }
    pub(super) fn progress(&self) -> u32 {
        self.progress.load(Ordering::Acquire)
    }
    pub(super) fn current(&self) -> u32 {
        self.current.load(Ordering::Acquire)
    }
    pub(super) fn request(&self) -> Option<Request> {
        self.requests.try_recv().ok()
    }
    pub(super) fn reply(&self, reply: Reply) -> bool {
        self.replies.send(reply).is_ok()
    }
    pub(super) fn cancel(&self) {
        self.cancelled.store(true, Ordering::Release);
    }
    pub(super) fn finish(&mut self) -> io::Result<()> {
        if self.running() {
            return Err(io::Error::other("PDF presentation is still running"));
        }
        let result = self
            .worker
            .take()
            .ok_or_else(|| io::Error::other("PDF presentation already finished"))?
            .join()
            .map_err(|_| io::Error::other("PDF presentation worker failed"))?;
        if result.is_err() && self.cancelled.load(Ordering::Acquire) {
            Err(io::Error::new(
                io::ErrorKind::Interrupted,
                "PDF presentation cancelled",
            ))
        } else {
            result
        }
    }
}

impl Drop for PdfPresentationWorker {
    fn drop(&mut self) {
        self.cancel();
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn unbounded_source_refusal_preserves_existing_destination() {
        let path = std::env::temp_dir().join(format!("pictura-pdf-worker-{}", std::process::id()));
        std::fs::write(&path, b"original").unwrap();
        let mut job = PdfPresentationWorker::start(path.to_string_lossy().into_owned(), 1);
        loop {
            if let Some(request) = job.request() {
                assert!(matches!(request, Request::Estimate(0)));
                assert!(job.reply(Reply::Estimate(Err(io::Error::other("unbounded source")))));
                break;
            }
            assert!(job.running());
            std::thread::yield_now();
        }
        while job.running() {
            std::thread::yield_now();
        }
        assert!(job.finish().is_err());
        assert_eq!(std::fs::read(&path).unwrap(), b"original");
        std::fs::remove_file(path).unwrap();
    }

    #[test]
    fn worker_requests_admission_before_loading() {
        let path =
            std::env::temp_dir().join(format!("pictura-pdf-worker-order-{}", std::process::id()));
        let mut job = PdfPresentationWorker::start(path.to_string_lossy().into_owned(), 1);
        let mut stage = 0;
        while job.running() {
            match job.request() {
                Some(Request::Estimate(0)) if stage == 0 => {
                    stage = 1;
                    assert!(job.reply(Reply::Estimate(Ok([10, 20, 30, 40]))));
                }
                Some(Request::Admission(100)) if stage == 1 => {
                    stage = 2;
                    assert!(job.reply(Reply::Admission(true)));
                }
                Some(Request::Load(0)) if stage == 2 => {
                    stage = 3;
                    let doc = Document::new(
                        1,
                        1,
                        pictura_core::ColorMode::Rgb,
                        pictura_core::BitDepth::Eight,
                    );
                    assert!(job.reply(Reply::Load(Ok(Box::new(doc)))));
                }
                Some(_) => panic!("unexpected worker request"),
                None => std::thread::yield_now(),
            }
        }
        assert_eq!(stage, 3);
        job.finish().unwrap();
        assert_eq!(job.progress(), 1000);
        assert!(std::fs::read(&path).unwrap().starts_with(b"%PDF-"));
        std::fs::remove_file(path).unwrap();
    }

    #[test]
    fn admitted_png_is_probed_and_decoded_from_one_buffer() {
        let source = std::env::temp_dir().join(format!(
            "pictura-pdf-worker-input-{}.png",
            std::process::id()
        ));
        let output = std::env::temp_dir().join(format!(
            "pictura-pdf-worker-output-{}.pdf",
            std::process::id()
        ));
        std::fs::write(
            &source,
            pictura_codec::encode_png_rgba(&[90, 40, 20, 255], 1, 1).unwrap(),
        )
        .unwrap();
        let mut job = PdfPresentationWorker::start_sources(
            output.to_string_lossy().into_owned(),
            vec![source.to_string_lossy().into_owned()],
            Vec::new(),
            pictura_codec::Policy::Preserve,
            None,
        );
        while job.running() {
            match job.request() {
                Some(Request::Admission(_)) => {
                    assert!(job.reply(Reply::Admission(true)));
                }
                Some(_) => panic!("a file source must not request an open view"),
                None => std::thread::yield_now(),
            }
        }
        job.finish().unwrap();
        assert!(std::fs::read(&output).unwrap().starts_with(b"%PDF-"));
        std::fs::remove_file(source).unwrap();
        std::fs::remove_file(output).unwrap();
    }

    #[test]
    fn reservation_lifetime() {
        for cancel in [false, true] {
            let governor: &'static pictura_core::memory::Governor = Box::leak(Box::new(
                pictura_core::memory::Governor::new(Default::default()),
            ));
            let path = std::env::temp_dir().join(format!(
                "pictura-pdf-reservation-{}-{cancel}.pdf",
                std::process::id()
            ));
            let mut job = PdfPresentationWorker::start_sources_on(
                path.to_string_lossy().into_owned(),
                vec![String::new()],
                Vec::new(),
                pictura_codec::Policy::Preserve,
                None,
                governor,
            );
            let amount = 128 * 1024 * 1024 + 64;
            while job.running() {
                match job.request() {
                    Some(Request::Estimate(0)) => {
                        assert!(job.reply(Reply::Estimate(Ok([amount, 0, 0, 0]))));
                    }
                    Some(Request::Admission(n)) => {
                        assert_eq!(n, amount);
                        assert!(job.reply(Reply::Admission(true)));
                    }
                    Some(Request::Load(0)) => {
                        assert_eq!(governor.reserved(), amount);
                        if cancel {
                            job.cancel();
                        } else {
                            let doc = Document::new(
                                1,
                                1,
                                pictura_core::ColorMode::Rgb,
                                pictura_core::BitDepth::Eight,
                            );
                            assert!(job.reply(Reply::Load(Ok(Box::new(doc)))));
                        }
                    }
                    Some(_) => panic!("unexpected worker request"),
                    None => std::thread::yield_now(),
                }
            }
            assert_eq!(job.finish().is_err(), cancel);
            assert_eq!(governor.reserved(), 0);
            let _ = std::fs::remove_file(path);
        }
    }

    #[test]
    fn cancellation_unblocks_pending_admission() {
        let path =
            std::env::temp_dir().join(format!("pictura-pdf-worker-admit-{}", std::process::id()));
        let mut job = PdfPresentationWorker::start(path.to_string_lossy().into_owned(), 1);
        loop {
            match job.request() {
                Some(Request::Estimate(0)) => {
                    assert!(job.reply(Reply::Estimate(Ok([10, 20, 30, 40]))));
                }
                Some(Request::Admission(100)) => break,
                Some(_) => panic!("unexpected worker request"),
                None => {
                    assert!(job.running());
                    std::thread::yield_now();
                }
            }
        }
        job.cancel();
        while job.running() {
            std::thread::yield_now();
        }
        assert_eq!(job.finish().unwrap_err().kind(), io::ErrorKind::Interrupted);
        assert!(!path.exists());
    }

    #[test]
    fn cancellation_unblocks_pending_source_request() {
        let path =
            std::env::temp_dir().join(format!("pictura-pdf-worker-cancel-{}", std::process::id()));
        let mut job = PdfPresentationWorker::start(path.to_string_lossy().into_owned(), 1);
        while job.request().is_none() {
            assert!(job.running());
            std::thread::yield_now();
        }
        job.cancel();
        while job.running() {
            std::thread::yield_now();
        }
        assert!(job.finish().is_err());
        assert!(!path.exists());
    }
}
