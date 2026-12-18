//! Which of several same-kind metadata resources a reader or writer uses.
//!
//! The rule, shared by every metadata scan so File Info, the XMP view, a save,
//! and the setters name the same block: the first parseable block, else the
//! first block with non-empty data, else the first block present. EXIF and
//! IPTC are parseable when they decode to at least one entry; XMP when it is
//! valid UTF-8 and a well-formed packet with an `rdf:Description`.

use crate::exif::parse_exif;
use crate::image_resources::{ImageResource, EXIF_DATA_1, EXIF_DATA_3, IPTC_NAA, XMP_METADATA};
use crate::iptc::parse_iptc;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub(crate) enum MetadataKind {
    Exif,
    Iptc,
    Xmp,
}

impl MetadataKind {
    fn matches(self, id: u16) -> bool {
        match self {
            MetadataKind::Exif => id == EXIF_DATA_1 || id == EXIF_DATA_3,
            MetadataKind::Iptc => id == IPTC_NAA,
            MetadataKind::Xmp => id == XMP_METADATA,
        }
    }

    fn parses(self, data: &[u8]) -> bool {
        match self {
            MetadataKind::Exif => !parse_exif(data).is_empty(),
            MetadataKind::Iptc => !parse_iptc(data).is_empty(),
            MetadataKind::Xmp => std::str::from_utf8(data).is_ok_and(crate::xmp::is_packet),
        }
    }
}

/// The index in `resources` of the `kind` block to read or edit, by the rule
/// in the module docs; `None` when the section has no block of that kind.
pub(crate) fn metadata_resource(resources: &[ImageResource], kind: MetadataKind) -> Option<usize> {
    let candidates = || {
        resources
            .iter()
            .enumerate()
            .filter(move |(_, r)| kind.matches(r.id))
    };
    candidates()
        .find(|(_, r)| kind.parses(&r.data))
        .or_else(|| candidates().find(|(_, r)| !r.data.is_empty()))
        .or_else(|| candidates().next())
        .map(|(index, _)| index)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::image_resources::{decode_image_resources, encode_image_resources, ICC_PROFILE};
    use crate::metadata::{
        iptc_extension, photoshop_rows, read_metadata, set_iptc_fields, set_xmp_packet,
        set_xmp_values, xmp_properties,
    };
    use crate::raster_metadata::raster_metadata;
    use crate::xmp::XmpField;
    use pictura_core::{BitDepth, ColorMode, Document};

    const TITLED: &str = r#"<x:xmpmeta xmlns:x="adobe:ns:meta/"><rdf:RDF xmlns:rdf="http://www.w3.org/1999/02/22-rdf-syntax-ns#"><rdf:Description rdf:about="" xmlns:dc="http://purl.org/dc/elements/1.1/" xmlns:photoshop="http://ns.adobe.com/photoshop/1.0/" xmlns:Iptc4xmpExt="http://iptc.org/std/Iptc4xmpExt/2008-02-29/" photoshop:Headline="Second" Iptc4xmpExt:MaxAvailWidth="640"><dc:title><rdf:Alt><rdf:li xml:lang="x-default">Second</rdf:li></rdf:Alt></dc:title></rdf:Description></rdf:RDF></x:xmpmeta>"#;

    fn resource(id: u16, data: &[u8]) -> ImageResource {
        crate::image_resources::frame_image_resource(id, "", data)
    }

    fn document_with(resources: &[ImageResource]) -> Document {
        let mut doc = Document::new(1, 1, ColorMode::Rgb, BitDepth::Eight);
        doc.image_resources = encode_image_resources(resources).into();
        doc
    }

    fn data_of(doc: &Document, id: u16) -> Vec<Vec<u8>> {
        decode_image_resources(doc)
            .into_iter()
            .filter(|r| r.id == id)
            .map(|r| r.data)
            .collect()
    }

    fn tiff_with_make() -> Vec<u8> {
        let make = b"ACME\x00";
        let mut out = b"II".to_vec();
        out.extend_from_slice(&42u16.to_le_bytes());
        out.extend_from_slice(&8u32.to_le_bytes());
        out.extend_from_slice(&1u16.to_le_bytes());
        out.extend_from_slice(&0x010fu16.to_le_bytes());
        out.extend_from_slice(&2u16.to_le_bytes());
        out.extend_from_slice(&(make.len() as u32).to_le_bytes());
        out.extend_from_slice(&26u32.to_le_bytes());
        out.extend_from_slice(&0u32.to_le_bytes());
        out.extend_from_slice(make);
        out
    }

    fn iim_object_name(name: &[u8]) -> Vec<u8> {
        let mut iim = vec![0x1c, 2, 5];
        iim.extend_from_slice(&(name.len() as u16).to_be_bytes());
        iim.extend_from_slice(name);
        iim
    }

    #[test]
    fn precedence_rule_per_kind() {
        let cases = [
            (MetadataKind::Exif, EXIF_DATA_3, tiff_with_make()),
            (MetadataKind::Iptc, IPTC_NAA, iim_object_name(b"Name")),
            (MetadataKind::Xmp, XMP_METADATA, TITLED.as_bytes().to_vec()),
        ];
        for (kind, id, valid) in cases {
            let other = resource(ICC_PROFILE, b"icc");
            let empty = resource(id, b"");
            let junk = resource(id, b"junk");
            let junk2 = resource(id, b"more junk");
            let good = resource(id, &valid);

            let parseable = [other.clone(), empty.clone(), junk.clone(), good.clone()];
            assert_eq!(metadata_resource(&parseable, kind), Some(3), "{kind:?}");
            let malformed = [other.clone(), empty.clone(), junk.clone(), junk2];
            assert_eq!(metadata_resource(&malformed, kind), Some(2), "{kind:?}");
            let empties = [other.clone(), empty.clone(), empty];
            assert_eq!(metadata_resource(&empties, kind), Some(1), "{kind:?}");
            assert_eq!(metadata_resource(&[other], kind), None, "{kind:?}");
        }
        // EXIF 1058 and 1059 are one kind.
        let mixed = [
            resource(EXIF_DATA_1, b"junk"),
            resource(EXIF_DATA_3, &tiff_with_make()),
        ];
        assert_eq!(metadata_resource(&mixed, MetadataKind::Exif), Some(1));
    }

    #[test]
    fn empty_first_xmp_yields_to_the_valid_packet() {
        let doc = document_with(&[
            resource(XMP_METADATA, b""),
            resource(XMP_METADATA, TITLED.as_bytes()),
        ]);
        assert_eq!(read_metadata(&doc).xmp, TITLED);
        assert_eq!(xmp_properties(&doc).title.as_deref(), Some("Second"));
        assert!(photoshop_rows(&doc)
            .iter()
            .any(|(path, value)| path.contains("Headline") && value == "Second"));
        assert!(iptc_extension::read_rows(&doc)
            .iter()
            .any(|(_, value)| value == "640"));
        assert_eq!(
            raster_metadata(&doc).xmp.as_deref(),
            Some(TITLED.as_bytes())
        );
    }

    #[test]
    fn xmp_setters_edit_the_picked_packet() {
        let start = [
            resource(XMP_METADATA, b""),
            resource(XMP_METADATA, TITLED.as_bytes()),
        ];
        let mut doc = document_with(&start);
        assert!(set_xmp_values(
            &mut doc,
            &[(XmpField::Title, vec!["Edited".to_string()])]
        ));
        let packets = data_of(&doc, XMP_METADATA);
        assert_eq!(packets.len(), 2);
        assert!(packets[0].is_empty());
        assert!(String::from_utf8_lossy(&packets[1]).contains("Edited"));
        assert_eq!(xmp_properties(&doc).title.as_deref(), Some("Edited"));

        let mut doc = document_with(&start);
        let replaced = TITLED.replace("Second", "Raw");
        assert!(set_xmp_packet(&mut doc, &replaced));
        let packets = data_of(&doc, XMP_METADATA);
        assert!(packets[0].is_empty());
        assert_eq!(packets[1], replaced.as_bytes());
        // Re-sending the picked packet is a no-op.
        assert!(!set_xmp_packet(&mut doc, &replaced));
    }

    #[test]
    fn malformed_first_exif_yields_to_the_valid_block() {
        let doc = document_with(&[
            resource(EXIF_DATA_1, b"not a tiff"),
            resource(EXIF_DATA_1, &tiff_with_make()),
        ]);
        assert_eq!(
            read_metadata(&doc).exif.get(0x010f),
            Some(&crate::exif::ExifValue::Ascii("ACME".into()))
        );
        assert_eq!(raster_metadata(&doc).exif, Some(tiff_with_make()));
    }

    #[test]
    fn malformed_first_iptc_yields_to_the_valid_block() {
        let mut doc = document_with(&[
            resource(IPTC_NAA, b"junk"),
            resource(IPTC_NAA, &iim_object_name(b"Old")),
        ]);
        assert_eq!(read_metadata(&doc).iptc.text(2, 5).as_deref(), Some("Old"));
        assert_eq!(raster_metadata(&doc).iptc, Some(iim_object_name(b"Old")));

        assert!(set_iptc_fields(&mut doc, &[(2, 5, "New".to_string())]));
        let blocks = data_of(&doc, IPTC_NAA);
        assert_eq!(blocks[0], b"junk");
        assert_eq!(read_metadata(&doc).iptc.text(2, 5).as_deref(), Some("New"));
    }

    #[test]
    fn all_empty_blocks_embed_nothing() {
        let doc = document_with(&[
            resource(EXIF_DATA_1, b""),
            resource(IPTC_NAA, b""),
            resource(XMP_METADATA, b""),
        ]);
        let raster = raster_metadata(&doc);
        assert!(raster.exif.is_none() && raster.iptc.is_none() && raster.xmp.is_none());
        assert!(read_metadata(&doc).is_empty());
    }
}
