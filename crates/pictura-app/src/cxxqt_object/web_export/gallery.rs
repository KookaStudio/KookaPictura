use std::fs::{self, DirBuilder, File, OpenOptions};
use std::io::{self, Write};
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicBool, AtomicU32, AtomicU64, Ordering};
use std::sync::Arc;
use std::thread::{self, JoinHandle};

use cxx_qt_lib::{QString, QStringList};
use pictura_core::memory::governor;

use super::ffi::GalleryConfig;
use crate::cxxqt_object::helpers::automate_raster::decode_srgb;
use crate::cxxqt_object::layer_codec::list_of_strings;

const MAX_SOURCES: usize = 256;
const MAX_OUTPUT: u64 = 1024 * 1024 * 1024;
const BASE_CSS: &str = "html{color-scheme:light}body{max-width:72rem;margin:0 auto;padding:clamp(1rem,5vw,4rem);font:1rem/1.5 system-ui;color:#22241f;background:#f6f5ee}h1{font:500 clamp(2rem,7vw,5rem)/1.1 Georgia,serif;margin:0}header{border-bottom:1px solid #d5d4cb;padding-bottom:1.75rem;margin-bottom:2rem}ul{padding:0;list-style:none}a{color:#2c5532}a:focus-visible{outline:2px solid currentColor;outline-offset:4px}li img,figure img{display:block;max-width:100%;height:auto}figure{margin:1rem 0}nav{display:flex;gap:1.5rem;flex-wrap:wrap}";
const GRID_CSS: &str = "ul{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,14rem),1fr));gap:1.5rem}li a{display:grid;gap:.45rem;align-content:start}";
const LIST_CSS: &str = "li{border-bottom:1px solid #d5d4cb;padding:.75rem 0}li a{display:grid;grid-template-columns:min(38vw,10rem) 1fr;gap:1.25rem;align-items:center}";

#[derive(Clone)]
struct GalleryOptions {
    title: String,
    subtitle: String,
    list: bool,
    htm: bool,
    dimensions: bool,
    large: u32,
    thumbnail: u32,
    quality: u8,
}

impl GalleryOptions {
    fn validate(&self) -> Result<(), &'static str> {
        if self.title.chars().count() > 256 || self.subtitle.chars().count() > 256 {
            return Err("The title and subtitle can contain at most 256 characters each.");
        }
        if !(1..=4096).contains(&self.large)
            || !(1..=1024).contains(&self.thumbnail)
            || self.thumbnail > self.large
        {
            return Err("Choose valid image sizes with the thumbnail no larger than the image.");
        }
        if !(1..=100).contains(&self.quality) {
            return Err("JPEG quality must be between 1 and 100.");
        }
        Ok(())
    }

    fn extension(&self) -> &'static str {
        if self.htm {
            "htm"
        } else {
            "html"
        }
    }
}

pub struct GalleryJob {
    cancelled: Arc<AtomicBool>,
    progress: Arc<AtomicU32>,
    result: Option<JoinHandle<Result<(), String>>>,
}

pub fn gallery_start(config: &GalleryConfig, files: &QStringList) -> Box<GalleryJob> {
    let cancelled = Arc::new(AtomicBool::new(false));
    let progress = Arc::new(AtomicU32::new(0));
    let worker_cancel = Arc::clone(&cancelled);
    let worker_progress = Arc::clone(&progress);
    let files: Vec<_> = list_of_strings(files)
        .into_iter()
        .map(PathBuf::from)
        .collect();
    let folder = config.folder.clone();
    let destination = PathBuf::from(&config.destination);
    let options = GalleryOptions {
        title: config.title.clone(),
        subtitle: config.subtitle.clone(),
        list: config.list_style,
        htm: config.htm,
        dimensions: config.dimensions,
        large: config.large,
        thumbnail: config.thumbnail,
        quality: config.quality,
    };
    let result = thread::spawn(move || {
        let sources = if folder.is_empty() {
            files
        } else {
            crate::cxxqt_object::helpers::automate_raster::photo_folder(
                Path::new(&folder),
                MAX_SOURCES,
                &worker_cancel,
            )?
        };
        write_gallery(
            &sources,
            &destination,
            &options,
            &worker_cancel,
            &worker_progress,
        )
    });
    Box::new(GalleryJob {
        cancelled,
        progress,
        result: Some(result),
    })
}

pub fn gallery_running(job: &GalleryJob) -> bool {
    job.result
        .as_ref()
        .is_some_and(|result| !result.is_finished())
}

pub fn gallery_cancel(job: &GalleryJob) {
    job.cancelled.store(true, Ordering::Release);
}

pub fn gallery_progress(job: &GalleryJob) -> u32 {
    job.progress.load(Ordering::Acquire)
}

pub fn gallery_finish(job: &mut GalleryJob) -> QString {
    if gallery_running(job) {
        return QString::from("Gallery export is still running.");
    }
    let Some(result) = job.result.take() else {
        return QString::from("The gallery job has already finished.");
    };
    match result.join() {
        Ok(Ok(())) => QString::default(),
        Ok(Err(reason)) => QString::from(reason.as_str()),
        Err(_) => QString::from("The gallery worker failed."),
    }
}

impl Drop for GalleryJob {
    fn drop(&mut self) {
        gallery_cancel(self);
    }
}

fn write_gallery(
    sources: &[PathBuf],
    destination: &Path,
    options: &GalleryOptions,
    cancelled: &AtomicBool,
    progress: &AtomicU32,
) -> Result<(), String> {
    match write_output(sources, destination, options, cancelled, progress) {
        Ok(()) => Ok(()),
        Err(error) => Err(error.to_string()),
    }
}

fn write_output(
    sources: &[PathBuf],
    destination: &Path,
    options: &GalleryOptions,
    cancelled: &AtomicBool,
    progress: &AtomicU32,
) -> io::Result<()> {
    write_output_with(
        sources,
        destination,
        options,
        cancelled,
        |value| {
            progress.store(value, Ordering::Release);
        },
        new_file,
        |cost| {
            governor()
                .reserve(cost, "Web Photo Gallery JPEG")
                .map_err(|error| io::Error::other(error.to_string()))
        },
    )
}

fn write_output_with<R, W: Write>(
    sources: &[PathBuf],
    destination: &Path,
    options: &GalleryOptions,
    cancelled: &AtomicBool,
    mut progress: impl FnMut(u32),
    mut open_output: impl FnMut(&Path) -> io::Result<W>,
    mut reserve_jpeg: impl FnMut(u64) -> io::Result<R>,
) -> io::Result<()> {
    options.validate().map_err(io::Error::other)?;
    if sources.is_empty() || sources.len() > MAX_SOURCES {
        return Err(io::Error::other(
            "A gallery needs between 1 and 256 images.",
        ));
    }
    for source in sources {
        if !crate::cxxqt_object::helpers::automate_raster::photo_extension(source) {
            return Err(io::Error::other(format!(
                "Unsupported image format: {}",
                source.display()
            )));
        }
    }
    let parent = destination
        .parent()
        .filter(|path| !path.as_os_str().is_empty())
        .filter(|_| destination.file_name().is_some())
        .ok_or_else(|| io::Error::other("Choose a new folder under an existing folder."))?;
    match destination.symlink_metadata() {
        Ok(_) => {
            return Err(io::Error::new(
                io::ErrorKind::AlreadyExists,
                "The gallery folder already exists.",
            ))
        }
        Err(error) if error.kind() == io::ErrorKind::NotFound => {}
        Err(error) => return Err(error),
    }
    check_cancel(cancelled)?;
    let stage = Stage::new(parent)?;
    let payload = stage.payload();
    fs::create_dir(&payload)?;
    for folder in ["pages", "images", "thumbnails"] {
        fs::create_dir(payload.join(folder))?;
    }
    let mut remaining = MAX_OUTPUT;
    let extension = options.extension();
    let mut index = open_output(&payload.join(format!("index.{extension}")))?;
    Counted {
        out: &mut index,
        remaining: &mut remaining,
    }
    .write_all(index_header(options).as_bytes())?;
    for (offset, source) in sources.iter().enumerate() {
        check_cancel(cancelled)?;
        let position = offset + 1;
        let name = source
            .file_name()
            .and_then(|part| part.to_str())
            .ok_or_else(|| io::Error::other(format!("Invalid filename: {}", source.display())))?;
        let image = decode_srgb(source)
            .map_err(|error| io::Error::other(format!("{}: {error}", source.display())))?;
        let mut output_size = [(0, 0); 2];
        for (index, (folder, bound)) in
            [("images", options.large), ("thumbnails", options.thumbnail)]
                .into_iter()
                .enumerate()
        {
            check_cancel(cancelled)?;
            let frame = dimensions((image.width, image.height), bound);
            let work = u64::from(frame.0) * u64::from(frame.1) * 4 + 1024 * 1024;
            let _reservation = reserve_jpeg(work)?;
            let (size, rgb) = scaled_rgb(&image.rgba, (image.width, image.height), bound)?;
            let file = open_output(&payload.join(format!("{folder}/{position:04}.jpg")))?;
            let mut out = Counted {
                out: file,
                remaining: &mut remaining,
            };
            pictura_codec::write_jpeg_rgb(&mut out, &rgb, size.0, size.1, options.quality)?;
            out.flush()?;
            output_size[index] = size;
        }
        drop(image);
        let mut detail = Counted {
            out: open_output(&payload.join(format!("pages/{position:04}.{extension}")))?,
            remaining: &mut remaining,
        };
        detail.write_all(
            detail_page(options, position, sources.len(), name, output_size[0]).as_bytes(),
        )?;
        detail.flush()?;
        Counted {
            out: &mut index,
            remaining: &mut remaining,
        }
        .write_all(index_card(options, position, name, output_size[1]).as_bytes())?;
        progress((position * 1000 / sources.len()) as u32);
    }
    Counted {
        out: &mut index,
        remaining: &mut remaining,
    }
    .write_all(b"</ul></main></body></html>\n")?;
    index.flush()?;
    drop(index);
    check_cancel(cancelled)?;
    stage.publish(destination)
}

fn check_cancel(cancelled: &AtomicBool) -> io::Result<()> {
    if cancelled.load(Ordering::Acquire) {
        return Err(io::Error::other("Gallery export cancelled."));
    }
    Ok(())
}

fn dimensions((width, height): (u32, u32), limit: u32) -> (u32, u32) {
    let longest = width.max(height);
    if longest <= limit {
        return (width, height);
    }
    let fit = |part| {
        let pixels =
            (u64::from(part) * u64::from(limit) + u64::from(longest / 2)) / u64::from(longest);
        (pixels as u32).max(1)
    };
    (fit(width), fit(height))
}

fn scaled_rgb(rgba: &[u8], source: (u32, u32), limit: u32) -> io::Result<((u32, u32), Vec<u8>)> {
    let (width, height) = (source.0 as usize, source.1 as usize);
    let expected = width
        .checked_mul(height)
        .and_then(|size| size.checked_mul(4));
    if expected != Some(rgba.len()) || width == 0 || height == 0 || limit == 0 {
        return Err(io::Error::other("Invalid source image size."));
    }
    let size = dimensions(source, limit);
    let (out_w, out_h) = (size.0 as usize, size.1 as usize);
    let mut rgb = Vec::new();
    let length = out_w
        .checked_mul(out_h)
        .and_then(|size| size.checked_mul(3))
        .ok_or_else(|| io::Error::other("Invalid gallery image size."))?;
    rgb.try_reserve_exact(length).map_err(io::Error::other)?;
    for y in 0..out_h {
        let source_y = ((2 * y + 1) * height / (2 * out_h)).min(height - 1);
        for x in 0..out_w {
            let source_x = ((2 * x + 1) * width / (2 * out_w)).min(width - 1);
            let pixel = (source_y * width + source_x) * 4;
            let alpha = u16::from(rgba[pixel + 3]);
            rgb.extend(rgba[pixel..pixel + 3].iter().map(|&value| {
                ((u16::from(value) * alpha + 255 * (255 - alpha) + 127) / 255) as u8
            }));
        }
    }
    Ok((size, rgb))
}

fn escape(text: &str) -> String {
    let mut out = String::new();
    for character in text.chars() {
        match character {
            '&' => out.push_str("&amp;"),
            '<' => out.push_str("&lt;"),
            '>' => out.push_str("&gt;"),
            '"' => out.push_str("&quot;"),
            '\0' => out.push('\u{fffd}'),
            _ => out.push(character),
        }
    }
    out
}

fn start_page(options: &GalleryOptions, page: &str, extra_css: &str) -> String {
    let title = escape(&options.title);
    let page = escape(page);
    let subtitle = if options.subtitle.is_empty() {
        String::new()
    } else {
        format!("<p>{}</p>", escape(&options.subtitle))
    };
    format!(
        r#"<!doctype html>
<html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>{page}</title><style>{BASE_CSS}{extra_css}</style></head>
<body><header><h1>{title}</h1>{subtitle}</header><main>"#
    )
}

fn index_header(options: &GalleryOptions) -> String {
    let css = if options.list { LIST_CSS } else { GRID_CSS };
    format!("{}<ul>\n", start_page(options, &options.title, css))
}

fn markup_dimensions(options: &GalleryOptions, (width, height): (u32, u32)) -> String {
    if options.dimensions {
        format!(r#" width="{width}" height="{height}""#)
    } else {
        String::new()
    }
}

fn index_card(
    options: &GalleryOptions,
    position: usize,
    filename: &str,
    size: (u32, u32),
) -> String {
    let extension = options.extension();
    let filename = escape(filename);
    let dimensions = markup_dimensions(options, size);
    format!(
        r#"<li><a href="pages/{position:04}.{extension}"><img src="thumbnails/{position:04}.jpg" alt=""{dimensions}><span>{filename}</span></a></li>
"#
    )
}

fn detail_page(
    options: &GalleryOptions,
    position: usize,
    count: usize,
    filename: &str,
    size: (u32, u32),
) -> String {
    let extension = options.extension();
    let mut output = start_page(options, filename, "");
    output.push_str(&format!(
        r#"<nav aria-label="Gallery"><a href="../index.{extension}">Home</a>"#
    ));
    if position > 1 {
        output.push_str(&format!(
            r#"<a href="{:04}.{extension}">Previous</a>"#,
            position - 1
        ));
    }
    if position < count {
        output.push_str(&format!(
            r#"<a href="{:04}.{extension}">Next</a>"#,
            position + 1
        ));
    }
    let filename = escape(filename);
    let dimensions = markup_dimensions(options, size);
    output.push_str(&format!(r#"</nav><figure><img src="../images/{position:04}.jpg" alt="{filename}"{dimensions}><figcaption>{filename}</figcaption></figure><p><a href="../images/{position:04}.jpg">Open JPEG</a></p></main></body></html>
"#));
    output
}

struct Counted<'a, W> {
    out: W,
    remaining: &'a mut u64,
}

impl<W: Write> Write for Counted<'_, W> {
    fn write(&mut self, data: &[u8]) -> io::Result<usize> {
        if data.len() as u64 > *self.remaining {
            return Err(io::Error::other(
                "The gallery exceeds its 1 GiB output limit.",
            ));
        }
        let written = self.out.write(data)?;
        *self.remaining -= written as u64;
        Ok(written)
    }

    fn flush(&mut self) -> io::Result<()> {
        self.out.flush()
    }
}

fn new_file(path: &Path) -> io::Result<File> {
    OpenOptions::new().create_new(true).write(true).open(path)
}

struct Stage(PathBuf);

impl Stage {
    fn new(parent: &Path) -> io::Result<Self> {
        static NEXT: AtomicU64 = AtomicU64::new(0);
        let mut create = DirBuilder::new();
        #[cfg(unix)]
        {
            use std::os::unix::fs::DirBuilderExt as _;
            create.mode(0o700);
        }
        for _ in 0..64 {
            let number = NEXT.fetch_add(1, Ordering::Relaxed);
            let path = parent.join(format!(".pictura-gallery-{}-{number}", std::process::id()));
            match create.create(&path) {
                Ok(()) => return Ok(Self(path)),
                Err(error) if error.kind() == io::ErrorKind::AlreadyExists => {}
                Err(error) => return Err(error),
            }
        }
        Err(io::Error::other(
            "Could not create a private gallery staging folder.",
        ))
    }

    fn payload(&self) -> PathBuf {
        self.0.join("gallery")
    }

    fn publish(self, destination: &Path) -> io::Result<()> {
        rename_exclusive(&self.payload(), destination)
    }
}

impl Drop for Stage {
    fn drop(&mut self) {
        let _ = fs::remove_dir_all(&self.0);
    }
}

#[cfg(any(target_os = "linux", target_os = "macos"))]
fn rename_exclusive(source: &Path, destination: &Path) -> io::Result<()> {
    use std::ffi::CString;
    use std::os::unix::ffi::OsStrExt as _;
    let source = CString::new(source.as_os_str().as_bytes())?;
    let destination = CString::new(destination.as_os_str().as_bytes())?;
    // The paths stay live and NUL-terminated through the exclusive rename.
    #[cfg(target_os = "linux")]
    let status = unsafe {
        libc::renameat2(
            libc::AT_FDCWD,
            source.as_ptr(),
            libc::AT_FDCWD,
            destination.as_ptr(),
            libc::RENAME_NOREPLACE,
        )
    };
    #[cfg(target_os = "macos")]
    let status =
        unsafe { libc::renamex_np(source.as_ptr(), destination.as_ptr(), libc::RENAME_EXCL) };
    if status != 0 {
        Err(io::Error::last_os_error())
    } else {
        Ok(())
    }
}

#[cfg(windows)]
fn rename_exclusive(source: &Path, destination: &Path) -> io::Result<()> {
    use std::os::windows::ffi::OsStrExt as _;

    #[link(name = "kernel32")]
    unsafe extern "system" {
        fn MoveFileW(existing: *const u16, new: *const u16) -> i32;
    }

    fn wide(path: &Path) -> io::Result<Vec<u16>> {
        let mut name: Vec<_> = path.as_os_str().encode_wide().collect();
        if name.contains(&0) {
            return Err(io::Error::new(
                io::ErrorKind::InvalidInput,
                "invalid gallery path",
            ));
        }
        name.push(0);
        Ok(name)
    }

    let source = wide(source)?;
    let destination = wide(destination)?;
    // SAFETY: both paths are NUL-terminated and live throughout the call.
    if unsafe { MoveFileW(source.as_ptr(), destination.as_ptr()) } == 0 {
        return Err(io::Error::last_os_error());
    }
    Ok(())
}

#[cfg(not(any(target_os = "linux", target_os = "macos", windows)))]
fn rename_exclusive(_: &Path, _: &Path) -> io::Result<()> {
    Err(io::Error::new(
        io::ErrorKind::Unsupported,
        "Exclusive gallery directory publication is unavailable.",
    ))
}

#[cfg(test)]
mod tests;
