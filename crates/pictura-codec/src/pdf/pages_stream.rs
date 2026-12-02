//! Incremental multipage PDF output. Each appended page is released before the next.

use std::io::{self, Write};

use pictura_core::{Document, PixelBuffer};

use super::{build_pages, header, object, Body, Dict, Obj, PdfEnv, PdfOptions};

/// A plain, flattened multipage PDF written to an already-created destination.
/// Editing data, live text and presentation metadata are not emitted. Security,
/// PDF standards, linearization and proof setup are rejected; callers own cancellation,
/// admission and atomic publication.
pub struct PdfPagesStream<W: Write> {
    out: W,
    position: usize,
    offsets: Vec<usize>,
    pages: Vec<u32>,
    options: PdfOptions,
}

impl<W: Write> PdfPagesStream<W> {
    pub fn new(mut out: W, options: &PdfOptions) -> io::Result<Self> {
        if options.security != super::Security::default() {
            return Err(io::Error::new(io::ErrorKind::Unsupported,
                "streaming PDF security options are not supported"));
        }
        if options.standard != super::Standard::None || options.fast_web_view || options.use_proof_setup {
            return Err(io::Error::new(io::ErrorKind::Unsupported,
                "streaming PDF standards, linearization and proof setup are not supported"));
        }
        let mut options = options.clone();
        options.normalize();
        let bytes = header(options.compatibility.minor());
        out.write_all(&bytes)?;
        Ok(Self { out, position: bytes.len(), offsets: vec![0, 0], pages: Vec::new(), options })
    }

    fn write(&mut self, bytes: &[u8]) -> io::Result<()> {
        let next = self.position.checked_add(bytes.len())
            .ok_or_else(|| io::Error::other("PDF offset overflow"))?;
        if u64::try_from(next).map_err(io::Error::other)? > 9_999_999_999 {
            return Err(io::Error::other("PDF cross-reference limit exceeded"));
        }
        self.out.write_all(bytes)?;
        self.position = next;
        Ok(())
    }

    fn object(&mut self, id: u32, body: &Body, map: &dyn Fn(u32) -> u32) -> io::Result<()> {
        let index = usize::try_from(id - 1).map_err(io::Error::other)?;
        if self.offsets.len() <= index { self.offsets.resize(index + 1, 0); }
        self.offsets[index] = self.position;
        self.write(format!("{id} 0 obj\n").as_bytes())?;
        let (obj, data) = match body {
            Body::Obj(obj) => (remap(obj, map), None),
            Body::Stream(dict, data) => {
                let mut dict = remap_dict(dict, map);
                dict.set("Length", Obj::Int(i64::try_from(data.len()).map_err(io::Error::other)?));
                (Obj::Dict(dict), Some(data.as_slice()))
            }
        };
        let mut bytes = Vec::new();
        object::write_obj(&mut bytes, &obj, id, None);
        self.write(&bytes)?;
        if let Some(data) = data {
            self.write(b"\nstream\n")?;
            self.write(data)?;
            self.write(b"\nendstream")?;
        }
        self.write(b"\nendobj\n")
    }

    /// Appends a flattened page. Errors leave the stream unusable for publication.
    pub fn append(&mut self, doc: &Document, composite: &PixelBuffer, env: &PdfEnv<'_>) -> io::Result<()> {
        if self.pages.len() >= super::import::MAX_PAGES { return Err(io::Error::other("PDF page limit exceeded")); }
        let built = build_pages(&[(doc, composite)], &self.options, env)
            .map_err(|e| io::Error::other(e.to_string()))?;
        let base = u32::try_from(self.offsets.len()).map_err(io::Error::other)?;
        let map = |n: u32| if n <= 2 { n } else { base + n - 2 };
        self.pages.push(map(built.page));
        for n in 3..built.info {
            self.object(map(n), built.objects.body(n), &map)?;
        }
        Ok(())
    }

    /// Completes the PDF; callers should publish the destination only on success.
    pub fn finish(mut self) -> io::Result<W> {
        if self.pages.is_empty() { return Err(io::Error::other("no PDF pages")); }
        let kids = self.pages.iter().copied().map(Obj::Ref).collect();
        let pages = Dict::typed("Pages").with("Kids", Obj::Array(kids))
            .with("Count", Obj::Int(self.pages.len() as i64));
        self.object(1, &Body::Obj(Dict::typed("Catalog").with("Pages", Obj::Ref(2)).into()), &|n| n)?;
        self.object(2, &Body::Obj(pages.into()), &|n| n)?;
        let xref = self.position;
        self.write(&object::xref_section(1, &self.offsets.clone()))?;
        let trailer = Dict::new().with("Root", Obj::Ref(1))
            .with("Size", Obj::Int(self.offsets.len() as i64 + 1));
        let mut bytes = b"trailer\n".to_vec();
        object::write_obj(&mut bytes, &trailer.into(), 0, None);
        bytes.extend_from_slice(format!("\nstartxref\n{xref}\n%%EOF\n").as_bytes());
        self.write(&bytes)?;
        Ok(self.out)
    }
}

fn remap_dict(dict: &Dict, map: &dyn Fn(u32) -> u32) -> Dict {
    Dict(dict.0.iter().map(|(key, value)| (key.clone(), remap(value, map))).collect())
}

fn remap(obj: &Obj, map: &dyn Fn(u32) -> u32) -> Obj {
    match obj {
        Obj::Ref(n) => Obj::Ref(map(*n)),
        Obj::Array(values) => Obj::Array(values.iter().map(|v| remap(v, map)).collect()),
        Obj::Dict(dict) => Obj::Dict(remap_dict(dict, map)),
        other => other.clone(),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn security_options_are_rejected_before_output() {
        for security in [
            super::super::Security { open_password: "secret".into(), ..Default::default() },
            super::super::Security { permissions_password: "secret".into(), ..Default::default() },
            super::super::Security { copying: false, ..Default::default() },
        ] {
            let options = PdfOptions { security, ..Default::default() };
            let mut out = Vec::new();
            assert!(PdfPagesStream::new(&mut out, &options).is_err());
            assert!(out.is_empty());
        }
    }

    #[test]
    fn standards_and_linearization_are_rejected_before_output() {
        let options = [
            PdfOptions { standard: super::super::Standard::X42008, ..Default::default() },
            PdfOptions { fast_web_view: true, ..Default::default() },
            PdfOptions { use_proof_setup: true, ..Default::default() },
        ];
        for option in options {
            let mut out = Vec::new();
            assert!(PdfPagesStream::new(&mut out, &option).is_err());
            assert!(out.is_empty());
        }
    }

    #[test]
    fn output_failure_propagates_from_page_write() {
        struct FailingOutput { remaining: usize }
        impl std::io::Write for FailingOutput {
            fn write(&mut self, data: &[u8]) -> io::Result<usize> {
                if self.remaining == 0 { return Err(io::Error::other("injected write failure")); }
                let written = data.len().min(self.remaining);
                self.remaining -= written;
                Ok(written)
            }
            fn flush(&mut self) -> io::Result<()> { Ok(()) }
        }
        let output = FailingOutput { remaining: 32 };
        let mut writer = PdfPagesStream::new(output, &PdfOptions::default()).unwrap();
        let doc = crate::pdf::tests::rgb_doc(2, 2, 72.0, None);
        assert!(writer.append(&doc, doc.composite.buffer(), &crate::pdf::tests::env()).is_err());
    }

    #[test]
    #[cfg(target_pointer_width = "64")]
    fn classic_xref_limit_is_refused_before_writing() {
        let mut writer = PdfPagesStream::new(Vec::new(), &PdfOptions::default()).unwrap();
        writer.position = 9_999_999_999;
        let before = writer.out.len();
        assert!(writer.write(b"x").is_err());
        assert_eq!(writer.out.len(), before);
    }

    #[test]
    fn offset_overflow_is_refused_before_writing() {
        let mut writer = PdfPagesStream::new(Vec::new(), &PdfOptions::default()).unwrap();
        writer.position = usize::MAX;
        let before = writer.out.len();
        assert!(writer.write(b"x").is_err());
        assert_eq!(writer.out.len(), before);
    }
}
