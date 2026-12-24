//! Pictura path-specific fill rules, bound to standard path resource payloads.
use crate::image_resources::{frame_image_resource, ImageResource};
use sha2::{Digest, Sha256};
use std::collections::BTreeMap;

const ID: u16 = 4974;
const NAME: &str = "KookaPicturaPathRules";
const MAGIC: &[u8] = b"KPRL\0\x01";
const MAX_ENTRIES: usize = 999;

pub(crate) fn is_owned(resource: &ImageResource) -> bool {
    resource.id == ID && resource.name == NAME
}

pub(crate) fn rules(resources: &[ImageResource]) -> Option<BTreeMap<u16, [u8; 32]>> {
    let mut owned = resources.iter().filter(|resource| is_owned(resource));
    let data = &owned.next()?.data;
    if owned.next().is_some() || !data.starts_with(MAGIC) || data.len() < 8 {
        return None;
    }
    let count = u16::from_be_bytes([data[6], data[7]]) as usize;
    if count > MAX_ENTRIES || data.len() != 8 + count * 34 {
        return None;
    }
    let mut result = BTreeMap::new();
    for record in data[8..].as_chunks::<34>().0 {
        let id = u16::from_be_bytes([record[0], record[1]]);
        if id != 1025 && !(2000..=2997).contains(&id) {
            return None;
        }
        let digest: [u8; 32] = record[2..].try_into().ok()?;
        if result.insert(id, digest).is_some() {
            return None;
        }
    }
    Some(result)
}

pub(crate) fn applies(
    rules: &Option<BTreeMap<u16, [u8; 32]>>,
    resources: &[ImageResource],
    path: &ImageResource,
) -> bool {
    let Some(expected) = rules.as_ref().and_then(|rules| rules.get(&path.id)) else {
        return false;
    };
    if resources
        .iter()
        .filter(|resource| resource.id == path.id)
        .count()
        != 1
    {
        return false;
    }
    &digest(&path.data) == expected
}

pub(crate) fn digest(data: &[u8]) -> [u8; 32] {
    Sha256::digest(data).into()
}

pub(crate) fn marker(paths: &[(u16, [u8; 32])]) -> Option<ImageResource> {
    if paths.is_empty() || paths.len() > MAX_ENTRIES {
        return None;
    }
    let mut bytes = MAGIC.to_vec();
    bytes.extend_from_slice(&(paths.len() as u16).to_be_bytes());
    for (id, digest) in paths {
        bytes.extend_from_slice(&id.to_be_bytes());
        bytes.extend_from_slice(digest);
    }
    Some(frame_image_resource(ID, NAME, &bytes))
}
