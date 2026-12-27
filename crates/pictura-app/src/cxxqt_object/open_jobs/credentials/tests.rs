use super::*;
use c2pa::{create_signer, Builder, BuilderIntent, DigitalSourceType, SigningAlg};
use openssl::asn1::Asn1Time;
use openssl::bn::BigNum;
use openssl::hash::MessageDigest;
use openssl::pkey::{PKey, Private};
use openssl::x509::extension::{
    AuthorityKeyIdentifier, BasicConstraints, ExtendedKeyUsage, KeyUsage, SubjectKeyIdentifier,
};
use openssl::x509::{X509NameBuilder, X509};

// The SDK checks issuer chains with X509_STRICT. Generate both certificates with
// OpenSSL so that the CA's subject key identifier and the leaf's authority key
// identifier use matching X.509 encodings. Only the CA goes in the trust store.
fn certificate(issuer: Option<(&X509, &PKey<Private>)>) -> (X509, PKey<Private>) {
    let key = PKey::generate_ed25519().unwrap();
    let mut name = X509NameBuilder::new().unwrap();
    let cn = if issuer.is_some() {
        "Fixture signer"
    } else {
        "Fixture CA"
    };
    name.append_entry_by_text("CN", cn).unwrap();
    name.append_entry_by_text("O", "Pictura tests").unwrap();
    let name = name.build();
    let mut cert = X509::builder().unwrap();
    cert.set_version(2).unwrap();
    let serial = BigNum::from_u32(if issuer.is_some() { 2 } else { 1 })
        .unwrap()
        .to_asn1_integer()
        .unwrap();
    cert.set_serial_number(&serial).unwrap();
    cert.set_not_before(&Asn1Time::days_from_now(0).unwrap())
        .unwrap();
    cert.set_not_after(&Asn1Time::days_from_now(2).unwrap())
        .unwrap();
    cert.set_subject_name(&name).unwrap();
    cert.set_pubkey(&key).unwrap();
    let mut constraints = BasicConstraints::new();
    let mut usage = KeyUsage::new();
    if let Some((ca, _)) = issuer {
        cert.set_issuer_name(ca.subject_name()).unwrap();
        usage.digital_signature();
        let eku = ExtendedKeyUsage::new().email_protection().build().unwrap();
        cert.append_extension(eku).unwrap();
        let authority = AuthorityKeyIdentifier::new()
            .keyid(true)
            .build(&cert.x509v3_context(Some(ca), None))
            .unwrap();
        cert.append_extension(authority).unwrap();
    } else {
        cert.set_issuer_name(&name).unwrap();
        constraints.ca();
        usage.key_cert_sign().crl_sign();
    }
    cert.append_extension(constraints.critical().build().unwrap())
        .unwrap();
    cert.append_extension(usage.critical().build().unwrap())
        .unwrap();
    let id = SubjectKeyIdentifier::new()
        .build(&cert.x509v3_context(None, None))
        .unwrap();
    cert.append_extension(id).unwrap();
    cert.sign(issuer.map_or(&key, |(_, k)| k), MessageDigest::null())
        .unwrap();
    (cert.build(), key)
}

fn images() -> [(&'static str, Vec<u8>); 2] {
    let png = pictura_codec::encode_png_rgba(&[255; 64], 4, 4).unwrap();
    let mut jpeg = Vec::new();
    pictura_codec::write_jpeg_rgb(&mut jpeg, &[128; 48], 4, 4, 90).unwrap();
    [("image/jpeg", jpeg), ("image/png", png)]
}

fn signed(format: &str, bytes: Vec<u8>, remote: bool, embed: bool) -> (Vec<u8>, String) {
    let (ca, ca_key) = certificate(None);
    let (leaf, key) = certificate(Some((&ca, &ca_key)));
    let anchor = ca.to_pem().unwrap();
    let mut chain = leaf.to_pem().unwrap();
    chain.extend_from_slice(&anchor);
    let signer = create_signer::from_keys(
        &chain,
        &key.private_key_to_pem_pkcs8().unwrap(),
        SigningAlg::Ed25519,
        None,
    )
    .unwrap();
    let context = Context::new().with_settings(offline_settings()).unwrap();
    let mut builder = Builder::from_context(context);
    builder.set_intent(BuilderIntent::Create(DigitalSourceType::Empty));
    if remote {
        builder
            .set_remote_url("https://example.invalid/source.c2pa")
            .set_no_embed(!embed);
    }
    let mut output = Cursor::new(Vec::new());
    builder
        .sign(
            signer.as_ref(),
            format,
            &mut Cursor::new(bytes),
            &mut output,
        )
        .unwrap();
    (output.into_inner(), String::from_utf8(anchor).unwrap())
}

#[test]
fn signed_source_and_trust() {
    for (format, source) in images() {
        let (bytes, anchor) = signed(format, source, false, true);
        assert_eq!(Credentials::inspect(&bytes), Credentials::Valid);
        assert!(Credentials::Valid.at_risk());
        let mut settings = offline_settings();
        settings.trust.anchors = Some(vec![c2pa::settings::TrustAnchor {
            trust_anchors: anchor,
            ..Default::default()
        }]);
        let context = Context::new().with_settings(settings).unwrap();
        let reader = Reader::from_context(context)
            .with_stream(format, Cursor::new(bytes))
            .unwrap();
        assert_eq!(
            Credentials::from_validation(reader.validation_state()),
            Credentials::Trusted,
            "{format}: {:?}",
            reader.validation_status()
        );
    }
}

#[test]
fn tampered_credentials() {
    let [(format, source), _] = images();
    let (mut bytes, _) = signed(format, source, false, true);
    // A JPEG comment changes signed bytes without disturbing the image or manifest.
    bytes.splice(2..2, [0xff, 0xfe, 0, 4, b'a', b'b']);
    assert_eq!(Credentials::inspect(&bytes), Credentials::Invalid);
    assert!(Credentials::Invalid.at_risk());
}

#[test]
fn absent_or_unsupported_credentials() {
    assert_eq!(
        Credentials::inspect(b"GIF89a"),
        Credentials::UnsupportedSource
    );
    assert!(!Credentials::UnsupportedSource.at_risk());
    for (format, source) in images() {
        assert_eq!(Credentials::inspect(&source), Credentials::Absent);
        assert!(!Credentials::Absent.at_risk());
        let (remote, _) = signed(format, source, true, false);
        assert_eq!(Credentials::inspect(&remote), Credentials::Remote);
        assert!(Credentials::Remote.at_risk());
    }
}

#[test]
fn remote_reference_on_output() {
    let [(format, source), _] = images();
    for (embed, expected) in [(false, Credentials::Remote), (true, Credentials::Valid)] {
        let (bytes, _) = signed(format, source.clone(), true, embed);
        let status = Credentials::inspect(&bytes);
        assert_eq!(status, expected);
        let mut doc = Document::from_rgba("remote", 4, 4, &[255; 64]);
        doc.image_resources = pictura_codec::raster_image_resources(&bytes)
            .unwrap()
            .into();
        let original = pictura_codec::read_metadata(&doc).xmp;
        assert!(original.contains("https://example.invalid/source.c2pa"));
        let mut snapshot = doc.clone();
        status.clean_output_document(&mut snapshot);
        let clean = pictura_codec::read_metadata(&snapshot).xmp;
        assert!(clean.contains("xmpMM:DocumentID"));
        assert!(!clean.contains("https://example.invalid/source.c2pa"));
        let mut metadata = pictura_codec::raster_metadata(&doc);
        status.clean_output_xmp(&mut metadata.xmp);
        assert_eq!(metadata.xmp.as_deref(), Some(clean.as_bytes()));
        assert_eq!(pictura_codec::read_metadata(&doc).xmp, original);
        let output = pictura_codec::embed_raster_metadata(&source, "jpg", &metadata).unwrap();
        assert_eq!(Credentials::inspect(&output), Credentials::Absent);
    }
}

#[test]
fn preserve_ambiguous_provenance() {
    let packet = |body: &str| {
        format!(
            "<x:xmpmeta xmlns:x='adobe:ns:meta/'><rdf:RDF \
             xmlns:rdf='http://www.w3.org/1999/02/22-rdf-syntax-ns#'>\
             <rdf:Description xmlns:dcterms='http://purl.org/dc/terms/'>\
             {body}</rdf:Description></rdf:RDF></x:xmpmeta>"
        )
    };
    let explicit = "<dcterms:provenance>https://example.invalid/a.C2PA?v=1</dcterms:provenance>";
    let ambiguous = "<dcterms:provenance>https://example.invalid/archive</dcterms:provenance>";
    for body in [
        ambiguous.to_owned(),
        format!("{explicit}{ambiguous}"),
        explicit.replace("a.C2PA?v=1", "archive?name=a.c2pa"),
        explicit.replace("https://example.invalid/a.C2PA?v=1", "self#jumbf=other"),
    ] {
        let original = Some(packet(&body).into_bytes());
        let mut output = original.clone();
        Credentials::Remote.clean_output_xmp(&mut output);
        assert_eq!(output, original);
    }
    for body in [
        explicit.to_owned(),
        explicit.replace("https://example.invalid/a.C2PA?v=1", "self#jumbf=c2pa/abc"),
    ] {
        let mut output = Some(packet(&body).into_bytes());
        Credentials::Valid.clean_output_xmp(&mut output);
        assert_eq!(output, Some(packet("").into_bytes()));
    }
}
