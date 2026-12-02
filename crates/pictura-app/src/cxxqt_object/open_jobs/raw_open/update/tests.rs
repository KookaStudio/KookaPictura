use super::super::tests::{crs_packet, fixture_dng, pending_with, stores, temp_dir, write};
use super::*;

fn run(pending: &PendingRaw, stores: &RawStores, update: Update) -> Result<DngOutcome, String> {
    update_source(
        SourceUpdate::new(pending, stores.clone(), update),
        &ImageBudget::default(),
        &|_| {},
        &|| false,
    )
}

fn exposure(value: f64) -> Box<PicturaRawSettings> {
    let mut settings = PicturaRawSettings::default();
    settings.basic.exposure = Some(value);
    Box::new(settings)
}

fn database_record(bytes: &[u8], stores: &RawStores, attributes: &str) {
    let path = stores.database.as_ref().unwrap();
    std::fs::create_dir_all(path).unwrap();
    let key = pictura_codec::raw_settings_key(bytes);
    write(
        path,
        &format!("{key}.xmp"),
        crs_packet(attributes).as_bytes(),
    );
}

#[test]
fn dng_settings_refuse_changed_source() {
    let dir = temp_dir();
    let path = write(&dir, "shot.dng", &fixture_dng(16, 12, true, None));
    let stores = stores(&dir, StoreKind::Sidecar);
    let pending = pending_with(&path, &stores);
    let changed = fixture_dng(
        16,
        12,
        true,
        Some(&crs_packet(r#"crs:Exposure2012="-0.50""#)),
    );
    write(&dir, "shot.dng", &changed);
    let result = run(&pending, &stores, Update::Save(exposure(1.0)));
    assert!(matches!(result, Err(error) if error.contains("changed after it was opened")));
    assert_eq!(std::fs::read(path).unwrap(), changed);
}

#[test]
fn ignore_dng_sidecar_prefers_embedded_then_database() {
    let dir = temp_dir();
    let base = crs_packet(r#"crs:Exposure2012="+0.20""#)
        .replace("crs:", "acr:")
        .replace("xmlns:crs", "xmlns:acr");
    let mut stores = stores(&dir, StoreKind::Sidecar);
    stores.ignore_dng_sidecar = true;
    let sidecar = crs_packet(r#"crs:Exposure2012="+0.60""#);
    for (packet, expected) in [(Some(base.as_str()), 0.2), (None, -0.5)] {
        let bytes = fixture_dng(16, 12, true, packet);
        let path = write(&dir, "shot.dng", &bytes);
        write(&dir, "shot.xmp", sidecar.as_bytes());
        database_record(&bytes, &stores, r#"crs:Exposure2012="-0.50""#);
        assert_eq!(
            pending_with(&path, &stores).seed.basic.exposure,
            Some(expected)
        );
        assert_eq!(
            std::fs::read(dir.join("shot.xmp")).unwrap(),
            sidecar.as_bytes()
        );
    }
}

#[test]
fn dng_reopens_with_competing_sidecar() {
    let dir = temp_dir();
    let path = write(&dir, "shot.dng", &fixture_dng(16, 12, true, None));
    let sidecar = crs_packet(r#"crs:Exposure2012="-0.60" crs:OpaqueCameraKey="keep""#);
    write(&dir, "shot.xmp", sidecar.as_bytes());
    let mut stores = stores(&dir, StoreKind::Sidecar);
    let pending = pending_with(&path, &stores);
    let result = run(&pending, &stores, Update::Save(exposure(1.0))).unwrap();
    assert!(matches!(result, DngOutcome::Rewritten { .. }));
    assert_eq!(pending_with(&path, &stores).seed.basic.exposure, Some(-0.6));
    stores.ignore_dng_sidecar = true;
    assert_eq!(pending_with(&path, &stores).seed.basic.exposure, Some(1.0));
    assert_eq!(
        std::fs::read(dir.join("shot.xmp")).unwrap(),
        sidecar.as_bytes()
    );
    let packet = pictura_codec::raw_xmp(&std::fs::read(path).unwrap()).unwrap();
    assert!(String::from_utf8(packet)
        .unwrap()
        .contains(r#"crs:OpaqueCameraKey="keep""#));
}

#[test]
fn failed_preview_leaves_source_unchanged() {
    let dir = temp_dir();
    let original = fixture_dng(16, 12, true, None);
    let mut bytes = original.clone();
    let ifd = u32::from_le_bytes(bytes[4..8].try_into().unwrap()) as usize;
    let count = u16::from_le_bytes(bytes[ifd..ifd + 2].try_into().unwrap()) as usize;
    let next = ifd + 2 + count * 12;
    bytes[next..next + 4].copy_from_slice(&u32::MAX.to_le_bytes());
    let path = write(&dir, "bad.dng", &bytes);
    let stores = stores(&dir, StoreKind::Database);
    let pending = pending_with(&path, &stores);
    assert!(run(&pending, &stores, Update::Previews(exposure(1.0))).is_err());
    assert_eq!(std::fs::read(path).unwrap(), bytes);
}

#[test]
fn dng_preview_update_uses_dialog_develop() {
    let dir = temp_dir();
    let packet = crs_packet(r#"crs:Exposure2012="-0.20""#);
    let original = fixture_dng(16, 12, true, Some(&packet));
    let stores = stores(&dir, StoreKind::Database);
    database_record(&original, &stores, r#"crs:Exposure2012="+0.50""#);
    let mut results = Vec::new();
    for (name, value) in [("low.dng", -2.0), ("high.dng", 1.0)] {
        let path = write(&dir, name, &original);
        let pending = pending_with(&path, &stores);
        let result = run(&pending, &stores, Update::Previews(exposure(value))).unwrap();
        assert!(matches!(result, DngOutcome::Rewritten { packet: None, .. }));
        let bytes = std::fs::read(&path).unwrap();
        assert_eq!(pictura_codec::raw_xmp(&bytes).unwrap(), packet.as_bytes());
        assert_eq!(pending_with(&path, &stores).seed.basic.exposure, Some(0.5));
        let jpeg = bytes
            .windows(3)
            .position(|w| w == [0xff, 0xd8, 0xff])
            .unwrap();
        let end = bytes[jpeg..]
            .windows(2)
            .position(|w| w == [0xff, 0xd9])
            .unwrap()
            + jpeg
            + 2;
        results.push(bytes[jpeg..end].to_vec());
    }
    assert_ne!(results[0], results[1]);
}
