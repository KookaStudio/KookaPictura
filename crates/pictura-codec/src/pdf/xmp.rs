//! The document's XMP metadata packet and the PDF / XMP date strings, kept
//! equal to the `/Info` entries as PDF/A-1 requires.

use super::options::Standard;
use pictura_core::{utc_date_time, utc_timestamp as xmp_date};

/// `D:YYYYMMDDHHmmSSZ`.
pub(crate) fn pdf_date(unix: i64) -> String {
    let (y, mo, d, h, mi, s) = utc_date_time(unix);
    format!("D:{y:04}{mo:02}{d:02}{h:02}{mi:02}{s:02}Z")
}

fn escape(text: &str) -> String {
    // XML 1.0 has no place for most control characters (Photoshop's type
    // text holds U+0003 for a soft line break): drop them so the packet stays
    // well-formed.
    let text: String = text
        .chars()
        .filter(|&c| {
            matches!(c, '\t' | '\n' | '\r' | '\u{20}'..='\u{D7FF}' | '\u{E000}'..='\u{FFFD}')
                || c >= '\u{10000}'
        })
        .collect();
    text.replace('&', "&amp;")
        .replace('<', "&lt;")
        .replace('>', "&gt;")
        .replace('"', "&quot;")
}

/// The metadata the packet and `/Info` share.
pub(crate) struct DocInfo<'a> {
    pub title: &'a str,
    pub producer: &'a str,
    pub creator: &'a str,
    pub now: i64,
    pub document_id: &'a str,
    /// Set when the page carries Photoshop's editing data (design D1 of
    /// `photoshop-pdf-remaining-editing-data`).
    pub photoshop: Option<&'a PhotoshopXmp>,
}

/// The `photoshop:` properties Photoshop writes beside its editing data.
pub(crate) struct PhotoshopXmp {
    /// The PSD colour-mode number.
    pub color_mode: u16,
    pub icc_profile: Option<String>,
    /// `(name, text)` per type layer, bottom first.
    pub text_layers: Vec<(String, String)>,
}

/// One description in Photoshop's nesting: a `TextLayers` bag of
/// `parseType="Resource"` entries, an empty text as a self-closed element.
fn photoshop_description(ps: &PhotoshopXmp) -> String {
    let mut out = format!(
        "   <rdf:Description rdf:about=\"\" xmlns:photoshop=\"http://ns.adobe.com/photoshop/1.0/\">\n\
         \x20   <photoshop:ColorMode>{}</photoshop:ColorMode>\n",
        ps.color_mode
    );
    if let Some(name) = &ps.icc_profile {
        out += &format!(
            "    <photoshop:ICCProfile>{}</photoshop:ICCProfile>\n",
            escape(name)
        );
    }
    if !ps.text_layers.is_empty() {
        out += "    <photoshop:TextLayers>\n     <rdf:Bag>\n";
        for (name, text) in &ps.text_layers {
            out += &format!(
                "      <rdf:li rdf:parseType=\"Resource\">\n\
                 \x20      <photoshop:LayerName>{}</photoshop:LayerName>\n",
                escape(name)
            );
            out += &if text.is_empty() {
                "       <photoshop:LayerText/>\n".to_string()
            } else {
                format!(
                    "       <photoshop:LayerText>{}</photoshop:LayerText>\n",
                    escape(text)
                )
            };
            out += "      </rdf:li>\n";
        }
        out += "     </rdf:Bag>\n    </photoshop:TextLayers>\n";
    }
    out + "   </rdf:Description>\n"
}

/// A complete XMP packet with Dublin Core, XMP basic, PDF, media management,
/// the standard's identification schema, and Photoshop's properties.
pub(crate) fn packet(info: &DocInfo, standard: Standard) -> String {
    let date = xmp_date(info.now);
    let mut descriptions = String::new();
    match standard {
        Standard::A1b2005 => descriptions.push_str(
            "   <rdf:Description rdf:about=\"\" xmlns:pdfaid=\"http://www.aiim.org/pdfa/ns/id/\">\n\
             \x20   <pdfaid:part>1</pdfaid:part>\n\
             \x20   <pdfaid:conformance>B</pdfaid:conformance>\n\
             \x20  </rdf:Description>\n",
        ),
        Standard::X42008 => descriptions.push_str(
            "   <rdf:Description rdf:about=\"\" xmlns:pdfxid=\"http://www.npes.org/pdfx/ns/id/\">\n\
             \x20   <pdfxid:GTS_PDFXVersion>PDF/X-4</pdfxid:GTS_PDFXVersion>\n\
             \x20  </rdf:Description>\n",
        ),
        _ => {}
    }
    // PDF/A-1 admits only predefined schemas, and TextLayers is not one (D2).
    if let Some(ps) = info.photoshop.filter(|_| standard != Standard::A1b2005) {
        descriptions.push_str(&photoshop_description(ps));
    }
    format!(
        "<?xpacket begin=\"\u{feff}\" id=\"W5M0MpCehiHzreSzNTczkc9d\"?>\n\
<x:xmpmeta xmlns:x=\"adobe:ns:meta/\">\n\
 <rdf:RDF xmlns:rdf=\"http://www.w3.org/1999/02/22-rdf-syntax-ns#\">\n\
   <rdf:Description rdf:about=\"\" xmlns:dc=\"http://purl.org/dc/elements/1.1/\">\n\
    <dc:format>application/pdf</dc:format>\n\
    <dc:title><rdf:Alt><rdf:li xml:lang=\"x-default\">{title}</rdf:li></rdf:Alt></dc:title>\n\
   </rdf:Description>\n\
   <rdf:Description rdf:about=\"\" xmlns:xmp=\"http://ns.adobe.com/xap/1.0/\">\n\
    <xmp:CreateDate>{date}</xmp:CreateDate>\n\
    <xmp:ModifyDate>{date}</xmp:ModifyDate>\n\
    <xmp:MetadataDate>{date}</xmp:MetadataDate>\n\
    <xmp:CreatorTool>{creator}</xmp:CreatorTool>\n\
   </rdf:Description>\n\
   <rdf:Description rdf:about=\"\" xmlns:pdf=\"http://ns.adobe.com/pdf/1.3/\">\n\
    <pdf:Producer>{producer}</pdf:Producer>\n\
    <pdf:Trapped>False</pdf:Trapped>\n\
   </rdf:Description>\n\
   <rdf:Description rdf:about=\"\" xmlns:xmpMM=\"http://ns.adobe.com/xap/1.0/mm/\">\n\
    <xmpMM:DocumentID>uuid:{id}</xmpMM:DocumentID>\n\
    <xmpMM:InstanceID>uuid:{id}</xmpMM:InstanceID>\n\
    <xmpMM:VersionID>1</xmpMM:VersionID>\n\
    <xmpMM:RenditionClass>default</xmpMM:RenditionClass>\n\
   </rdf:Description>\n\
{descriptions} </rdf:RDF>\n\
</x:xmpmeta>\n\
<?xpacket end=\"w\"?>",
        title = escape(info.title),
        creator = escape(info.creator),
        producer = escape(info.producer),
        id = info.document_id,
    )
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn escaping_drops_what_xml_cannot_hold() {
        assert_eq!(
            escape("a\u{3}b\0<c>\t\u{FFFE}\u{1F600}"),
            "ab&lt;c&gt;\t\u{1F600}"
        );
    }

    #[test]
    fn dates_format_in_utc() {
        // 2026-10-17 12:34:56 UTC.
        let t = 1_792_240_496;
        assert_eq!(pdf_date(t), "D:20261017123456Z");
        assert_eq!(xmp_date(t), "2026-10-17T12:34:56Z");
        assert_eq!(xmp_date(0), "1970-01-01T00:00:00Z");
    }

    #[test]
    fn the_packet_identifies_the_standard() {
        let info = DocInfo {
            title: "a <b>",
            producer: "Kooka Pictura",
            creator: "Kooka Pictura",
            now: 0,
            document_id: "00",
            photoshop: None,
        };
        let a = packet(&info, Standard::A1b2005);
        assert!(a.contains("<pdfaid:part>1</pdfaid:part>"));
        assert!(a.contains("<pdfaid:conformance>B</pdfaid:conformance>"));
        assert!(a.contains("a &lt;b&gt;"));
        assert!(packet(&info, Standard::X42008).contains(">PDF/X-4<"));
        assert!(!packet(&info, Standard::None).contains("pdfaid"));
    }
}
