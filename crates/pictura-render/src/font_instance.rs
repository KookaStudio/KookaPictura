//! A variable font's named instances (`fvar`), so a style a host font picker
//! lists ("Bold", "Condensed Light") renders at that instance's coordinates.

use rustybuzz::ttf_parser::{self, Tag};

/// One `fvar` named instance: its axis coordinates in user units and its
/// PostScript name.
#[derive(Debug, PartialEq)]
pub(crate) struct NamedInstance {
    pub coords: Vec<(Tag, f32)>,
    pub postscript: String,
}

fn u16_at(data: &[u8], at: usize) -> Option<u16> {
    Some(u16::from_be_bytes(data.get(at..at + 2)?.try_into().ok()?))
}

fn fixed_at(data: &[u8], at: usize) -> Option<f32> {
    let bits = i32::from_be_bytes(data.get(at..at + 4)?.try_into().ok()?);
    Some(bits as f32 / 65536.0)
}

fn name(ttf: &ttf_parser::Face, id: u16) -> Option<String> {
    ttf.names()
        .into_iter()
        .filter(|n| n.name_id == id)
        .find_map(|n| n.to_string())
}

fn key(name: &str) -> String {
    name.chars()
        .filter(|c| !c.is_whitespace())
        .flat_map(char::to_lowercase)
        .collect()
}

/// The named instance whose subfamily name matches `style` (case and spacing
/// ignored; an empty style means "Regular"), or `None` for a font without
/// `fvar` or without such an instance. `default_postscript` names the default
/// face, whose prefix builds the PostScript name of an instance that gives
/// none.
pub(crate) fn named_instance(
    ttf: &ttf_parser::Face,
    style: &str,
    default_postscript: &str,
) -> Option<NamedInstance> {
    let fvar = ttf.raw_face().table(Tag::from_bytes(b"fvar"))?;
    let axes_offset = usize::from(u16_at(fvar, 4)?);
    let axis_count = usize::from(u16_at(fvar, 8)?);
    let axis_size = usize::from(u16_at(fvar, 10)?);
    let instance_count = usize::from(u16_at(fvar, 12)?);
    let instance_size = usize::from(u16_at(fvar, 14)?);
    if axis_size < 20 || instance_size < 4 + 4 * axis_count {
        return None;
    }
    let wanted = match key(style) {
        k if k.is_empty() => "regular".to_string(),
        k => k,
    };
    let tags: Vec<Tag> = (0..axis_count)
        .map(|i| {
            let at = axes_offset + i * axis_size;
            fvar.get(at..at + 4)
                .map(|b| Tag::from_bytes(&[b[0], b[1], b[2], b[3]]))
        })
        .collect::<Option<_>>()?;
    let instances = axes_offset + axis_count * axis_size;
    for i in 0..instance_count {
        let at = instances + i * instance_size;
        let subfamily = u16_at(fvar, at)?;
        if name(ttf, subfamily).map(|n| key(&n)) != Some(wanted.clone()) {
            continue;
        }
        let coords = tags
            .iter()
            .enumerate()
            .map(|(axis, &tag)| Some((tag, fixed_at(fvar, at + 4 + 4 * axis)?)))
            .collect::<Option<Vec<_>>>()?;
        let given = (instance_size >= 6 + 4 * axis_count)
            .then(|| u16_at(fvar, at + 4 + 4 * axis_count))
            .flatten()
            .filter(|&id| id != 0xFFFF)
            .and_then(|id| name(ttf, id));
        let postscript = given.unwrap_or_else(|| {
            let prefix = default_postscript.split('-').next().unwrap_or_default();
            let style: String = style.split_whitespace().collect();
            let style = if style.is_empty() { "Regular" } else { &style };
            format!("{prefix}-{style}")
        });
        return Some(NamedInstance { coords, postscript });
    }
    None
}

#[cfg(test)]
mod tests;
