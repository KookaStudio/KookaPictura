//! Atomic incremental PDF presentation output.

use std::io;
use std::sync::atomic::{AtomicBool, Ordering};

use pictura_codec::pdf::{PdfEnv, PdfOptions, PdfPagesStream, PdfPresentationOptions};
use pictura_core::Document;

use super::super::helpers::safe_io;

/// The producer supplies the practical page reservation before loading each
/// source. Its four terms cover source bytes, decoded source, rendered page and
/// encoding workspace; this is not a bound on third-party allocations.
pub(super) fn write_pages(
    path: &str,
    protected: &super::alias::ProtectedInputs,
    count: usize,
    options: &PdfOptions,
    presentation: Option<PdfPresentationOptions>,
    env: &PdfEnv<'_>,
    cancelled: &AtomicBool,
    mut estimate: impl FnMut(usize) -> io::Result<[u64; 4]>,
    mut admit: impl FnMut(u64) -> bool,
    mut load: impl FnMut(usize) -> io::Result<Document>,
    mut progress: impl FnMut(usize),
) -> io::Result<()> {
    if count == 0 || count > pictura_codec::pdf::import::MAX_PAGES {
        return Err(io::Error::new(
            io::ErrorKind::InvalidInput,
            "invalid PDF page count",
        ));
    }
    let check_cancel = || {
        if cancelled.load(Ordering::Acquire) {
            Err(io::Error::new(
                io::ErrorKind::Interrupted,
                "PDF presentation cancelled",
            ))
        } else {
            Ok(())
        }
    };
    check_cancel()?;
    protected.check(std::path::Path::new(path))?;
    safe_io::write_atomically_checked(
        path,
        false,
        |out| {
            let mut writer = match presentation {
                Some(presentation) => PdfPagesStream::new_presentation(out, options, presentation)?,
                None => PdfPagesStream::new(out, options)?,
            };
            for index in 0..count {
                check_cancel()?;
                let needed = checked_peak(&estimate(index)?)
                    .ok_or_else(|| io::Error::other("PDF page memory estimate overflow"))?;
                if !admit(needed) {
                    return Err(io::Error::other("insufficient memory for PDF page"));
                }
                check_cancel()?;
                let document = load(index)?;
                check_cancel()?;
                writer.append(&document, document.composite.buffer(), env)?;
                check_cancel()?;
                drop(document);
                progress(index + 1);
            }
            writer.finish()?;
            check_cancel()
        },
        || {
            check_cancel()?;
            protected.check(std::path::Path::new(path))
        },
    )
}

/// Checked sum used by producers to include every simultaneously live buffer.
pub(super) fn checked_peak(parts: &[u64]) -> Option<u64> {
    parts
        .iter()
        .try_fold(0u64, |total, part| total.checked_add(*part))
}

#[cfg(test)]
mod tests {
    use super::*;
    use pictura_core::{BitDepth, ColorMode};
    use std::cell::Cell;

    fn env() -> PdfEnv<'static> {
        PdfEnv {
            jpeg: &|_| None,
            now: 0,
            entropy: [0; 32],
            title: String::new(),
            live_text: None,
            proof: None,
            editing_doc: None,
        }
    }

    #[test]
    fn admission_precedes_load_and_overflow_is_refused() {
        assert_eq!(checked_peak(&[u64::MAX, 1]), None);
        let path =
            std::env::temp_dir().join(format!("pictura-pdf-admission-{}", std::process::id()));
        let loads = Cell::new(0);
        let result = write_pages(
            path.to_str().unwrap(),
            &super::super::alias::ProtectedInputs::empty(),
            1,
            &PdfOptions::default(),
            None,
            &env(),
            &AtomicBool::new(false),
            |_| Ok([100, 0, 0, 0]),
            |_| false,
            |_| {
                loads.set(loads.get() + 1);
                Ok(Document::new(1, 1, ColorMode::Rgb, BitDepth::Eight))
            },
            |_| {},
        );
        assert!(result.is_err());
        assert_eq!(loads.get(), 0);
        assert!(!path.exists());
        let admitted = Cell::new(false);
        let overflow = write_pages(
            path.to_str().unwrap(),
            &super::super::alias::ProtectedInputs::empty(),
            1,
            &PdfOptions::default(),
            None,
            &env(),
            &AtomicBool::new(false),
            |_| Ok([u64::MAX, 1, 0, 0]),
            |_| {
                admitted.set(true);
                true
            },
            |_| {
                loads.set(loads.get() + 1);
                Ok(Document::new(1, 1, ColorMode::Rgb, BitDepth::Eight))
            },
            |_| {},
        );
        assert!(overflow.is_err());
        assert!(!admitted.get());
        assert_eq!(loads.get(), 0);
        assert!(!path.exists());
    }

    #[test]
    fn cancel_during_page_keeps_existing_destination() {
        let path = std::env::temp_dir().join(format!("pictura-pdf-cancel-{}", std::process::id()));
        std::fs::write(&path, b"original").unwrap();
        let cancelled = AtomicBool::new(false);
        let jpeg = |_: &pictura_codec::pdf::JpegRequest<'_>| {
            cancelled.store(true, Ordering::Release);
            Some(vec![0xff, 0xd8, 0xff, 0xd9])
        };
        let env = PdfEnv {
            jpeg: &jpeg,
            now: 0,
            entropy: [0; 32],
            title: String::new(),
            live_text: None,
            proof: None,
            editing_doc: None,
        };
        let options = PdfOptions {
            compression: pictura_codec::pdf::Compression::Jpeg,
            ..PdfOptions::default()
        };
        let result = write_pages(
            path.to_str().unwrap(),
            &super::super::alias::ProtectedInputs::empty(),
            1,
            &options,
            None,
            &env,
            &cancelled,
            |_| Ok([100, 0, 0, 0]),
            |_| true,
            |_| Ok(Document::new(1, 1, ColorMode::Rgb, BitDepth::Eight)),
            |_| {},
        );
        assert_eq!(result.unwrap_err().kind(), io::ErrorKind::Interrupted);
        assert_eq!(std::fs::read(&path).unwrap(), b"original");
        std::fs::remove_file(path).unwrap();
    }
    #[test]
    fn estimates_and_loads_each_page_in_sequence() {
        let path =
            std::env::temp_dir().join(format!("pictura-pdf-sequence-{}", std::process::id()));
        let events = std::cell::RefCell::new(Vec::new());
        let result = write_pages(
            path.to_str().unwrap(),
            &super::super::alias::ProtectedInputs::empty(),
            2,
            &PdfOptions::default(),
            None,
            &env(),
            &AtomicBool::new(false),
            |index| {
                events.borrow_mut().push(("estimate", index));
                Ok([100, 0, 0, 0])
            },
            |_| true,
            |index| {
                events.borrow_mut().push(("load", index));
                Ok(Document::new(1, 1, ColorMode::Rgb, BitDepth::Eight))
            },
            |count| events.borrow_mut().push(("progress", count)),
        );
        assert!(result.is_ok());
        assert_eq!(
            *events.borrow(),
            [
                ("estimate", 0),
                ("load", 0),
                ("progress", 1),
                ("estimate", 1),
                ("load", 1),
                ("progress", 2)
            ]
        );
        std::fs::remove_file(path).unwrap();
    }

    #[test]
    fn invalid_count_and_late_load_failure_preserve_destination() {
        let path = std::env::temp_dir().join(format!("pictura-pdf-failure-{}", std::process::id()));
        std::fs::write(&path, b"original").unwrap();
        let loads = Cell::new(0);
        for count in [0, 501] {
            let result = write_pages(
                path.to_str().unwrap(),
                &super::super::alias::ProtectedInputs::empty(),
                count,
                &PdfOptions::default(),
                None,
                &env(),
                &AtomicBool::new(false),
                |_| Ok([100, 0, 0, 0]),
                |_| true,
                |_| {
                    loads.set(loads.get() + 1);
                    Ok(Document::new(1, 1, ColorMode::Rgb, BitDepth::Eight))
                },
                |_| {},
            );
            assert!(result.is_err());
        }
        assert_eq!(loads.get(), 0);
        let result = write_pages(
            path.to_str().unwrap(),
            &super::super::alias::ProtectedInputs::empty(),
            2,
            &PdfOptions::default(),
            None,
            &env(),
            &AtomicBool::new(false),
            |_| Ok([100, 0, 0, 0]),
            |_| true,
            |index| {
                if index == 1 {
                    return Err(io::Error::other("unreadable"));
                }
                Ok(Document::new(1, 1, ColorMode::Rgb, BitDepth::Eight))
            },
            |_| {},
        );
        assert!(result.is_err());
        assert_eq!(std::fs::read(&path).unwrap(), b"original");
        std::fs::remove_file(path).unwrap();
    }

    #[test]
    fn alias_created_during_job_is_not_replaced() {
        let dir =
            std::env::temp_dir().join(format!("pictura-pdf-late-alias-{}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        let source = dir.join("source.png");
        let output = dir.join("output.pdf");
        std::fs::write(&source, b"source").unwrap();
        let protected =
            super::super::alias::ProtectedInputs::new(&[source.to_string_lossy().into_owned()])
                .unwrap();
        let result = write_pages(
            output.to_str().unwrap(),
            &protected,
            1,
            &PdfOptions::default(),
            None,
            &env(),
            &AtomicBool::new(false),
            |_| Ok([100, 0, 0, 0]),
            |_| true,
            |_| {
                std::fs::hard_link(&source, &output)?;
                Ok(Document::new(1, 1, ColorMode::Rgb, BitDepth::Eight))
            },
            |_| {},
        );
        assert!(result.is_err());
        assert_eq!(std::fs::read(&source).unwrap(), b"source");
        assert_eq!(std::fs::read(&output).unwrap(), b"source");
        std::fs::remove_dir_all(dir).unwrap();
    }

    #[test]
    fn pdf_presentation_write_failure_preserves_destination() {
        struct Failing<'a> {
            out: &'a mut std::io::BufWriter<std::fs::File>,
            remaining: usize,
        }
        impl std::io::Write for Failing<'_> {
            fn write(&mut self, data: &[u8]) -> io::Result<usize> {
                if self.remaining == 0 {
                    return Err(io::Error::other("injected output failure"));
                }
                let size = data.len().min(self.remaining);
                let written = std::io::Write::write(self.out, &data[..size])?;
                self.remaining -= written;
                Ok(written)
            }
            fn flush(&mut self) -> io::Result<()> {
                std::io::Write::flush(self.out)
            }
        }
        let dir =
            std::env::temp_dir().join(format!("pictura-pdf-write-error-{}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        let path = dir.join("existing.pdf");
        std::fs::write(&path, b"original").unwrap();
        let result = safe_io::write_atomically_checked(
            path.to_str().unwrap(),
            false,
            |out| {
                let mut failing = Failing { out, remaining: 32 };
                let mut writer = PdfPagesStream::new(&mut failing, &PdfOptions::default())?;
                let document = Document::new(1, 1, ColorMode::Rgb, BitDepth::Eight);
                writer.append(&document, document.composite.buffer(), &env())
            },
            || Ok(()),
        );
        assert!(result.is_err());
        assert_eq!(std::fs::read(&path).unwrap(), b"original");
        assert_eq!(std::fs::read_dir(&dir).unwrap().count(), 1);
        std::fs::remove_dir_all(dir).unwrap();
    }
}
