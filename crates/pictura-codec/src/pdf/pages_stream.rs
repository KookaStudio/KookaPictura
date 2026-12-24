//! Incremental multipage PDF output. Each appended page is released before the next.

use std::io::{self, Write};

use pictura_core::{Document, PixelBuffer};

use super::{build_pages, header, object, Body, Dict, Obj, PdfEnv, PdfOptions};

/// Full-screen presentation options expressed by the PDF page dictionaries.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct PdfPresentationOptions {
    /// Maximum display time for each page. None leaves advance under user control.
    pub advance_seconds: Option<u16>,
    pub transition: PdfPageTransition,
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum PdfPageTransition {
    #[default]
    None,
    Dissolve,
    WipeLeftToRight,
    VerticalBlinds,
    BoxIn,
}

impl PdfPresentationOptions {
    fn apply_to_page(self, page: &mut Dict) {
        if let Some(seconds) = self.advance_seconds {
            page.set("Dur", Obj::Int(i64::from(seconds)));
        }

        let style = match self.transition {
            PdfPageTransition::None => "R",
            PdfPageTransition::Dissolve => "Dissolve",
            PdfPageTransition::WipeLeftToRight => "Wipe",
            PdfPageTransition::VerticalBlinds => "Blinds",
            PdfPageTransition::BoxIn => "Box",
        };
        let mut transition = Dict::typed("Trans").with("S", Obj::name(style));
        if self.transition != PdfPageTransition::None {
            transition.set("D", Obj::Int(1));
        }
        match self.transition {
            PdfPageTransition::WipeLeftToRight => transition.set("Di", Obj::Int(0)),
            PdfPageTransition::VerticalBlinds => transition.set("Dm", Obj::name("V")),
            PdfPageTransition::BoxIn => transition.set("M", Obj::name("I")),
            PdfPageTransition::None | PdfPageTransition::Dissolve => {}
        }
        page.set("Trans", transition.into());
    }
}

/// A flattened multipage PDF written to an already-created destination.
/// Editing data and live text are not emitted. Security,
/// PDF standards, linearization and proof setup are rejected; callers own cancellation,
/// admission and atomic publication.
pub struct PdfPagesStream<W: Write> {
    out: W,
    position: usize,
    offsets: Vec<usize>,
    pages: Vec<u32>,
    options: PdfOptions,
    presentation: Option<PdfPresentationOptions>,
}

impl<W: Write> PdfPagesStream<W> {
    pub fn new(out: W, options: &PdfOptions) -> io::Result<Self> {
        Self::start(out, options, None)
    }

    /// Start a stream with standard full-screen and page-presentation entries.
    pub fn new_presentation(
        out: W,
        options: &PdfOptions,
        presentation: PdfPresentationOptions,
    ) -> io::Result<Self> {
        if presentation
            .advance_seconds
            .is_some_and(|seconds| !(1..=300).contains(&seconds))
        {
            return Err(io::Error::new(
                io::ErrorKind::InvalidInput,
                "PDF presentation advance interval must be between 1 and 300 seconds",
            ));
        }
        Self::start(out, options, Some(presentation))
    }

    fn start(
        mut out: W,
        options: &PdfOptions,
        presentation: Option<PdfPresentationOptions>,
    ) -> io::Result<Self> {
        if options.security != super::Security::default() {
            return Err(io::Error::new(
                io::ErrorKind::Unsupported,
                "streaming PDF security options are not supported",
            ));
        }
        if options.standard != super::Standard::None
            || options.fast_web_view
            || options.use_proof_setup
        {
            return Err(io::Error::new(
                io::ErrorKind::Unsupported,
                "streaming PDF standards, linearization and proof setup are not supported",
            ));
        }
        let mut options = options.clone();
        options.normalize();
        let bytes = header(options.compatibility.minor());
        out.write_all(&bytes)?;
        Ok(Self {
            out,
            position: bytes.len(),
            offsets: vec![0, 0],
            pages: Vec::new(),
            options,
            presentation,
        })
    }

    fn write(&mut self, bytes: &[u8]) -> io::Result<()> {
        let next = self
            .position
            .checked_add(bytes.len())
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
        if self.offsets.len() <= index {
            self.offsets.resize(index + 1, 0);
        }
        self.offsets[index] = self.position;
        self.write(format!("{id} 0 obj\n").as_bytes())?;
        let (obj, data) = match body {
            Body::Obj(obj) => (remap(obj, map), None),
            Body::Stream(dict, data) => {
                let mut dict = remap_dict(dict, map);
                dict.set(
                    "Length",
                    Obj::Int(i64::try_from(data.len()).map_err(io::Error::other)?),
                );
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
    pub fn append(
        &mut self,
        doc: &Document,
        composite: &PixelBuffer,
        env: &PdfEnv<'_>,
    ) -> io::Result<()> {
        if self.pages.len() >= super::import::MAX_PAGES {
            return Err(io::Error::other("PDF page limit exceeded"));
        }
        let mut built = build_pages(&[(doc, composite)], &self.options, env)
            .map_err(|e| io::Error::other(e.to_string()))?;
        if let Some(presentation) = self.presentation {
            let Body::Obj(Obj::Dict(mut page)) = built.objects.body(built.page).clone() else {
                unreachable!("build_pages creates a page dictionary");
            };
            presentation.apply_to_page(&mut page);
            built.objects.set(built.page, Body::Obj(page.into()));
        }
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
        if self.pages.is_empty() {
            return Err(io::Error::other("no PDF pages"));
        }
        let kids = self.pages.iter().copied().map(Obj::Ref).collect();
        let pages = Dict::typed("Pages")
            .with("Kids", Obj::Array(kids))
            .with("Count", Obj::Int(self.pages.len() as i64));
        let mut catalog = Dict::typed("Catalog").with("Pages", Obj::Ref(2));
        if self.presentation.is_some() {
            catalog.set("PageMode", Obj::name("FullScreen"));
        }
        self.object(1, &Body::Obj(catalog.into()), &|n| n)?;
        self.object(2, &Body::Obj(pages.into()), &|n| n)?;
        let xref = self.position;
        self.write(&object::xref_section(1, &self.offsets.clone()))?;
        let trailer = Dict::new()
            .with("Root", Obj::Ref(1))
            .with("Size", Obj::Int(self.offsets.len() as i64 + 1));
        let mut bytes = b"trailer\n".to_vec();
        object::write_obj(&mut bytes, &trailer.into(), 0, None);
        bytes.extend_from_slice(format!("\nstartxref\n{xref}\n%%EOF\n").as_bytes());
        self.write(&bytes)?;
        Ok(self.out)
    }
}

fn remap_dict(dict: &Dict, map: &dyn Fn(u32) -> u32) -> Dict {
    Dict(
        dict.0
            .iter()
            .map(|(key, value)| (key.clone(), remap(value, map)))
            .collect(),
    )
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
    fn streamed_presentation_writes_pdf_fields() {
        let doc = crate::pdf::tests::rgb_doc(2, 1, 72.0, None);
        let options = crate::pdf::tests::plain_options();
        let env = crate::pdf::tests::env();
        for (transition, advance_seconds, expected) in [
            (
                PdfPageTransition::None,
                None,
                "/Trans <</Type /Trans/S /R>>",
            ),
            (
                PdfPageTransition::Dissolve,
                Some(1),
                "/Trans <</Type /Trans/S /Dissolve/D 1>>",
            ),
            (
                PdfPageTransition::WipeLeftToRight,
                Some(7),
                "/Trans <</Type /Trans/S /Wipe/D 1/Di 0>>",
            ),
            (
                PdfPageTransition::VerticalBlinds,
                Some(300),
                "/Trans <</Type /Trans/S /Blinds/D 1/Dm /V>>",
            ),
            (
                PdfPageTransition::BoxIn,
                None,
                "/Trans <</Type /Trans/S /Box/D 1/M /I>>",
            ),
        ] {
            let presentation = PdfPresentationOptions {
                advance_seconds,
                transition,
            };
            let mut writer =
                PdfPagesStream::new_presentation(Vec::new(), &options, presentation).unwrap();
            for _ in 0..2 {
                writer.append(&doc, doc.composite.buffer(), &env).unwrap();
            }
            let bytes = writer.finish().unwrap();
            let pdf = crate::pdf::tests::text(&bytes);
            let catalog = pdf
                .split("endobj")
                .find(|object| object.contains("/Type /Catalog"))
                .unwrap();
            assert!(catalog.contains("/PageMode /FullScreen"));
            let pages = pdf
                .split("endobj")
                .filter(|object| object.contains("/Type /Page/"))
                .collect::<Vec<_>>();
            assert_eq!(pages.len(), 2);
            for page in pages {
                assert!(page.contains(expected), "{page}");
                if let Some(seconds) = advance_seconds {
                    assert!(page.contains(&format!("/Dur {seconds}/Trans ")), "{page}");
                } else {
                    assert!(!page.contains("/Dur "), "{page}");
                }
            }
        }
    }

    #[test]
    fn invalid_presentation_delay_is_refused_before_output() {
        for seconds in [0, 301] {
            let mut bytes = Vec::new();
            let presentation = PdfPresentationOptions {
                advance_seconds: Some(seconds),
                ..PdfPresentationOptions::default()
            };
            assert!(PdfPagesStream::new_presentation(
                &mut bytes,
                &PdfOptions::default(),
                presentation
            )
            .is_err());
            assert!(bytes.is_empty());
        }
    }

    #[test]
    fn security_options_are_rejected_before_output() {
        for security in [
            super::super::Security {
                open_password: "secret".into(),
                ..Default::default()
            },
            super::super::Security {
                permissions_password: "secret".into(),
                ..Default::default()
            },
            super::super::Security {
                copying: false,
                ..Default::default()
            },
        ] {
            let options = PdfOptions {
                security,
                ..Default::default()
            };
            let mut out = Vec::new();
            assert!(PdfPagesStream::new(&mut out, &options).is_err());
            assert!(out.is_empty());
        }
    }

    #[test]
    fn standards_and_linearization_are_rejected_before_output() {
        let options = [
            PdfOptions {
                standard: super::super::Standard::X42008,
                ..Default::default()
            },
            PdfOptions {
                fast_web_view: true,
                ..Default::default()
            },
            PdfOptions {
                use_proof_setup: true,
                ..Default::default()
            },
        ];
        for option in options {
            let mut out = Vec::new();
            assert!(PdfPagesStream::new(&mut out, &option).is_err());
            assert!(out.is_empty());
        }
    }

    #[test]
    fn output_failure_propagates_from_page_write() {
        struct FailingOutput {
            remaining: usize,
        }
        impl std::io::Write for FailingOutput {
            fn write(&mut self, data: &[u8]) -> io::Result<usize> {
                if self.remaining == 0 {
                    return Err(io::Error::other("injected write failure"));
                }
                let written = data.len().min(self.remaining);
                self.remaining -= written;
                Ok(written)
            }
            fn flush(&mut self) -> io::Result<()> {
                Ok(())
            }
        }
        let output = FailingOutput { remaining: 32 };
        let mut writer = PdfPagesStream::new(output, &PdfOptions::default()).unwrap();
        let doc = crate::pdf::tests::rgb_doc(2, 2, 72.0, None);
        assert!(writer
            .append(&doc, doc.composite.buffer(), &crate::pdf::tests::env())
            .is_err());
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
