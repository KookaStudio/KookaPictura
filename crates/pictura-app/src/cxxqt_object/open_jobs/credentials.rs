//! A snapshot of the admitted source bytes. Never serialize this into output metadata.

use c2pa::{Context, Error, Reader, Settings, ValidationState};
use pictura_codec::xmp::tree;
use pictura_core::Document;
use std::io::Cursor;

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub(in crate::cxxqt_object) enum Credentials {
    #[default]
    UnsupportedSource,
    Absent,
    Remote,
    UnsupportedManifest,
    Invalid,
    Valid,
    Trusted,
}

fn offline_settings() -> Settings {
    let mut settings = Settings::default();
    settings.core.allowed_network_hosts = Some(Vec::new());
    settings.verify.remote_manifest_fetch = false;
    settings.verify.ocsp_fetch = false;
    settings.verify.verify_after_reading = true;
    settings
}

impl Credentials {
    pub(super) fn inspect(bytes: &[u8]) -> Self {
        let format = if bytes.starts_with(b"\xff\xd8\xff") {
            "image/jpeg"
        } else if bytes.starts_with(b"\x89PNG\r\n\x1a\n") {
            "image/png"
        } else {
            return Self::UnsupportedSource;
        };
        let Ok(context) = Context::new().with_settings(offline_settings()) else {
            return Self::UnsupportedManifest;
        };
        match Reader::from_context(context).with_stream(format, Cursor::new(bytes)) {
            Ok(reader) => Self::from_validation(reader.validation_state()),
            Err(Error::JumbfNotFound) => Self::Absent,
            Err(Error::RemoteManifestUrl(_) | Error::RemoteManifestFetch(_)) => Self::Remote,
            Err(
                Error::UnsupportedType
                | Error::UnknownAlgorithm
                | Error::CoseSignatureAlgorithmNotSupported
                | Error::ClaimVersion
                | Error::VersionCompatibility(_),
            ) => Self::UnsupportedManifest,
            Err(_) => Self::Invalid,
        }
    }

    pub(in crate::cxxqt_object) fn clean_output_document(self, snapshot: &mut Document) {
        if self.at_risk() {
            let metadata = pictura_codec::raster_metadata(snapshot);
            if let Some(clean) = metadata
                .xmp
                .as_deref()
                .and_then(Self::without_manifest_link)
            {
                pictura_codec::set_xmp_packet(snapshot, &clean);
            }
        }
    }

    pub(in crate::cxxqt_object) fn clean_output_xmp(self, xmp: &mut Option<Vec<u8>>) {
        if self.at_risk() {
            if let Some(clean) = xmp.as_deref().and_then(Self::without_manifest_link) {
                *xmp = Some(clean.into_bytes());
            }
        }
    }

    fn without_manifest_link(bytes: &[u8]) -> Option<String> {
        const DC_TERMS: &str = "http://purl.org/dc/terms/";
        let packet = std::str::from_utf8(bytes).ok()?;
        let properties = tree::read(packet, DC_TERMS);
        // dcterms:provenance is also used for ordinary ownership and custody records.
        let mut links = properties.leaves.iter().filter(|leaf| {
            leaf.path
                .first()
                .is_some_and(|name| name == "provenance" || name.starts_with("provenance["))
        });
        let link = links.next()?;
        if link.path != ["provenance"] || links.next().is_some() {
            return None;
        }
        let value = link.value.trim();
        let explicit_manifest = value.split_once("://").is_some_and(|(scheme, rest)| {
            let path = rest.split(['?', '#']).next().unwrap_or_default();
            (scheme.eq_ignore_ascii_case("https") || scheme.eq_ignore_ascii_case("http"))
                && !value.contains(char::is_whitespace)
                && path.split_once('/').is_some_and(|(host, path)| {
                    !host.is_empty() && path.to_ascii_lowercase().ends_with(".c2pa")
                })
        });
        if !explicit_manifest && !value.starts_with("self#jumbf=c2pa/") {
            return None;
        }
        let remove = tree::Update {
            path: vec!["provenance".into()],
            shape: tree::Shape::Simple,
            values: Vec::new(),
        };
        tree::patch(packet, DC_TERMS, &[remove])
    }

    fn from_validation(state: ValidationState) -> Self {
        match state {
            ValidationState::Invalid => Self::Invalid,
            ValidationState::Valid => Self::Valid,
            ValidationState::Trusted => Self::Trusted,
        }
    }

    pub(in crate::cxxqt_object) fn at_risk(self) -> bool {
        !matches!(self, Self::Absent | Self::UnsupportedSource)
    }

    pub(in crate::cxxqt_object) fn description(self) -> &'static str {
        match self {
            Self::UnsupportedSource => "Not checked (only JPEG and PNG are supported)",
            Self::Absent => "No embedded credentials",
            Self::Remote => "Possible remote credentials (link not checked offline)",
            Self::UnsupportedManifest => "Unsupported credentials",
            Self::Invalid => "Invalid credentials",
            Self::Valid => "Integrity verified offline, signer trust not established",
            Self::Trusted => "Integrity verified offline, signer trusted",
        }
    }
}

#[cfg(test)]
mod tests;
