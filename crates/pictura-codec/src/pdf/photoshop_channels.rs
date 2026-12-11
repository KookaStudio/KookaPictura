//! Alpha and spot channels in Photoshop's editing data, as Photoshop CC 2015
//! writes them (OpenSpec change `photoshop-pdf-remaining-editing-data`, design
//! D7): an `Alph` block after `FMsk` describes every extra channel and holds
//! the alpha pixels, and `/SpotChannels` holds each spot plane as an image.

use std::io::Write as _;

use crate::image_resources::{
    channel_names_from_resources, decode_display_info, decode_section, encode_display_info,
    encode_image_resources, encode_pascal_names, encode_unicode_names, frame_image_resource,
    masked_display_info, ChannelDisplayInfo, ALPHA_NAMES_PASCAL, ALPHA_NAMES_UNICODE, DISPLAY_INFO,
    MASKED_AREAS_MODE, SELECTED_AREAS_MODE, SPOT_CHANNEL_MODE,
};

/// The PSD Alpha Identifiers resource: one `u32` per extra channel.
const ALPHA_IDENTIFIERS: u16 = 1053;

/// The resources the `Alph` block replaces: Photoshop's editing data carries
/// none of them.
const CHANNEL_RESOURCES: [u16; 4] = [
    ALPHA_NAMES_PASCAL,
    ALPHA_NAMES_UNICODE,
    ALPHA_IDENTIFIERS,
    DISPLAY_INFO,
];

/// One extra channel as the PSD's resources describe it.
#[derive(Debug, Clone, PartialEq)]
pub(super) struct ExtraChannel {
    pub name: String,
    pub info: ChannelDisplayInfo,
    pub id: u32,
}

impl ExtraChannel {
    pub(super) fn is_spot(&self) -> bool {
        self.info.mode == SPOT_CHANNEL_MODE
    }

    /// The value outside an alpha's data rect: Photoshop's references leave
    /// a Masked Areas channel black there and a Selected Areas one white.
    fn background(&self) -> u8 {
        if self.info.mode == SELECTED_AREAS_MODE {
            255
        } else {
            0
        }
    }
}

/// The `count` extra channels the resources section describes, in channel
/// order; a missing name, entry, or identifier gets Pictura's default.
pub(super) fn extra_channels(section: &[u8], count: usize, colors: usize) -> Vec<ExtraChannel> {
    let (found, _) = decode_section(section);
    let names = channel_names_from_resources(&found).unwrap_or_default();
    let infos = found
        .iter()
        .find(|r| r.id == DISPLAY_INFO)
        .map(|r| decode_display_info(&r.data))
        .unwrap_or_default();
    let ids: Vec<u32> = found
        .iter()
        .find(|r| r.id == ALPHA_IDENTIFIERS)
        .map(|r| {
            r.data
                .as_chunks::<4>()
                .0
                .iter()
                .map(|b| u32::from_be_bytes(*b))
                .collect()
        })
        .unwrap_or_default();
    (0..count)
        .map(|i| ExtraChannel {
            name: names
                .get(i)
                .map(|n| n.trim_end_matches('\0').to_owned())
                .unwrap_or_else(|| format!("Alpha {}", i + 1)),
            info: infos.get(i).copied().unwrap_or_else(masked_display_info),
            id: ids.get(i).copied().unwrap_or((colors + i) as u32),
        })
        .collect()
}

/// `section` without the channel resources, its unparsed tail kept.
pub(super) fn without_channel_resources(section: &[u8]) -> Vec<u8> {
    let (found, consumed) = decode_section(section);
    let kept: Vec<_> = found
        .into_iter()
        .filter(|r| !CHANNEL_RESOURCES.contains(&r.id))
        .collect();
    [encode_image_resources(&kept), section[consumed..].to_vec()].concat()
}

/// The channel resources for `channels`, as Pictura's PSD writer frames them.
pub(super) fn channel_resources(channels: &[ExtraChannel]) -> Vec<u8> {
    let names: Vec<String> = channels.iter().map(|c| c.name.clone()).collect();
    let infos: Vec<ChannelDisplayInfo> = channels.iter().map(|c| c.info).collect();
    let ids: Vec<u8> = channels.iter().flat_map(|c| c.id.to_be_bytes()).collect();
    encode_image_resources(&[
        frame_image_resource(ALPHA_NAMES_PASCAL, "", &encode_pascal_names(&names)),
        frame_image_resource(ALPHA_NAMES_UNICODE, "", &encode_unicode_names(&names)),
        frame_image_resource(DISPLAY_INFO, "", &encode_display_info(&infos)),
        frame_image_resource(ALPHA_IDENTIFIERS, "", &ids),
    ])
}

fn item(out: &mut Vec<u8>, key: &[u8; 4], data: &[u8]) {
    out.resize(out.len().next_multiple_of(4), 0);
    out.extend_from_slice(b"8BIM");
    out.extend_from_slice(key);
    out.extend_from_slice(&(data.len() as u32).to_be_bytes());
    out.extend_from_slice(data);
}

fn kind(mode: u8) -> &'static [u8; 4] {
    match mode {
        SPOT_CHANNEL_MODE => b"spot",
        SELECTED_AREAS_MODE => b"sele",
        _ => b"prot",
    }
}

/// The `Alph` block's data: the total and extra channel counts, then per
/// channel its length, index, a word that is 0 only for Masked Areas, and
/// tagged items. `plane(i, y, row)` gives row `y` of channel `i`; a spot has
/// no `data` item.
/// The data rect is the whole canvas, so no background value is assumed.
pub(super) fn alph_block(
    channels: &[ExtraChannel],
    colors: usize,
    width: usize,
    height: usize,
    mut plane: impl FnMut(usize, usize, &mut Vec<u8>) -> Option<()>,
) -> Option<Vec<u8>> {
    let mut out = Vec::new();
    out.extend_from_slice(&((colors + channels.len()) as u32).to_be_bytes());
    out.extend_from_slice(&(channels.len() as u32).to_be_bytes());
    let mut row = Vec::with_capacity(width);
    for (i, channel) in channels.iter().enumerate() {
        let mut record = Vec::new();
        record.extend_from_slice(&((colors + i) as u32).to_be_bytes());
        let masked = channel.info.mode == MASKED_AREAS_MODE;
        record.extend_from_slice(&(if masked { 0i32 } else { -1 }).to_be_bytes());
        let units: Vec<u16> = channel.name.encode_utf16().collect();
        let mut name = (units.len() as u32).to_be_bytes().to_vec();
        units
            .iter()
            .for_each(|u| name.extend_from_slice(&u.to_be_bytes()));
        item(&mut record, b"name", &name);
        item(
            &mut record,
            b"kind",
            &[&b"8BIM"[..], kind(channel.info.mode)].concat(),
        );
        let opacity = (f64::from(channel.info.opacity.min(100)) * 2.55).round() as u8;
        item(&mut record, b"opac", &[opacity]);
        let mut color = channel.info.color_space.to_be_bytes().to_vec();
        channel
            .info
            .components
            .iter()
            .for_each(|c| color.extend_from_slice(&c.to_be_bytes()));
        item(&mut record, b"colr", &color);
        item(&mut record, b"id  ", &channel.id.to_be_bytes());
        if !channel.is_spot() {
            let mut data = Vec::new();
            for v in [0, 0, height as u32, width as u32] {
                data.extend_from_slice(&v.to_be_bytes());
            }
            data.extend_from_slice(&3u16.to_be_bytes());
            let mut z = flate2::write::ZlibEncoder::new(data, flate2::Compression::default());
            for y in 0..height {
                plane(i, y, &mut row)?;
                for x in (1..width).rev() {
                    row[x] = row[x].wrapping_sub(row[x - 1]);
                }
                z.write_all(&row).ok()?;
            }
            item(&mut record, b"data", &z.finish().ok()?);
        }
        out.extend_from_slice(&(record.len() as u32).to_be_bytes());
        out.extend_from_slice(&record);
    }
    out.resize(out.len().next_multiple_of(4), 0);
    Some(out)
}

/// One channel read back from an `Alph` block: its description and, for an
/// alpha, its plane; a spot's plane comes from `/SpotChannels`.
pub(super) struct ReadChannel {
    pub channel: ExtraChannel,
    pub plane: Option<Vec<u8>>,
}

fn be32(b: &[u8], at: usize) -> Option<u32> {
    Some(u32::from_be_bytes(b.get(at..at + 4)?.try_into().ok()?))
}

/// The channels of an `Alph` block over a `width` × `height` canvas, or
/// `None` when it does not parse.
pub(super) fn read_alph(block: &[u8], width: usize, height: usize) -> Option<Vec<ReadChannel>> {
    let count = be32(block, 4)? as usize;
    let mut at = 8;
    let mut out = Vec::new();
    for _ in 0..count {
        let len = be32(block, at)? as usize;
        let record = block.get(at + 4..at + 4 + len)?;
        at += 4 + len;
        let mut channel = ExtraChannel {
            name: String::new(),
            info: masked_display_info(),
            id: be32(record, 0)?,
        };
        let mut plane = None;
        let mut p = 8;
        while p + 12 <= record.len() {
            let key = record.get(p + 4..p + 8)?;
            let n = be32(record, p + 8)? as usize;
            let data = record.get(p + 12..p + 12 + n)?;
            match key {
                b"name" => {
                    let units = be32(data, 0)? as usize;
                    let utf16: Vec<u16> = data
                        .get(4..4 + units * 2)?
                        .as_chunks::<2>()
                        .0
                        .iter()
                        .map(|b| u16::from_be_bytes(*b))
                        .collect();
                    channel.name = String::from_utf16_lossy(&utf16);
                }
                b"kind" => {
                    channel.info.mode = match data.get(4..8)? {
                        b"spot" => SPOT_CHANNEL_MODE,
                        b"sele" => SELECTED_AREAS_MODE,
                        _ => MASKED_AREAS_MODE,
                    }
                }
                b"opac" => {
                    channel.info.opacity = (f64::from(*data.first()?) / 2.55).round() as u16;
                }
                b"colr" => {
                    let word = |i: usize| u16::from_be_bytes([data[i], data[i + 1]]);
                    if data.len() >= 10 {
                        channel.info.color_space = word(0);
                        channel.info.components = [word(2), word(4), word(6), word(8)];
                    }
                }
                b"id  " => channel.id = be32(data, 0)?,
                b"data" => plane = Some(data),
                _ => {}
            }
            p = (p + 12 + n).next_multiple_of(4);
        }
        let plane = match plane {
            Some(data) => Some(alpha_plane(data, &channel, width, height)?),
            None => None,
        };
        out.push(ReadChannel { channel, plane });
    }
    Some(out)
}

/// An alpha's canvas plane from its `data` item: the rect's rows, raw or zip
/// with prediction, over the channel's background.
fn alpha_plane(
    data: &[u8],
    channel: &ExtraChannel,
    width: usize,
    height: usize,
) -> Option<Vec<u8>> {
    let rect: Vec<i64> = (0..4)
        .map(|i| be32(data, i * 4).map(|v| i64::from(v as i32)))
        .collect::<Option<_>>()?;
    let (top, left, bottom, right) = (rect[0], rect[1], rect[2], rect[3]);
    if top < 0 || left < 0 || bottom > height as i64 || right > width as i64 {
        return None;
    }
    let (rw, rh) = (
        (right - left).max(0) as usize,
        (bottom - top).max(0) as usize,
    );
    let compression = u16::from_be_bytes(data.get(16..18)?.try_into().ok()?);
    let body = data.get(18..)?;
    let mut rows = match compression {
        0 => body.get(..rw * rh)?.to_vec(),
        2 | 3 => {
            let mut out = Vec::with_capacity(rw * rh);
            std::io::Read::read_to_end(
                &mut std::io::Read::take(flate2::read::ZlibDecoder::new(body), (rw * rh) as u64),
                &mut out,
            )
            .ok()?;
            out
        }
        _ => return None,
    };
    if rows.len() != rw * rh {
        return None;
    }
    if compression == 3 {
        for row in rows.chunks_exact_mut(rw.max(1)) {
            for x in 1..row.len() {
                row[x] = row[x].wrapping_add(row[x - 1]);
            }
        }
    }
    let mut plane = vec![channel.background(); width * height];
    for (y, row) in rows.chunks_exact(rw.max(1)).enumerate().take(rh) {
        let at = (top as usize + y) * width + left as usize;
        plane[at..at + rw].copy_from_slice(row);
    }
    Some(plane)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn channel(name: &str, mode: u8, opacity: u16) -> ExtraChannel {
        ExtraChannel {
            name: name.into(),
            info: ChannelDisplayInfo {
                color_space: 0,
                components: [0xffff, 0, 0, 0],
                opacity,
                mode,
            },
            id: 7,
        }
    }

    #[test]
    fn an_alph_block_reads_back() {
        let (width, height) = (5, 3);
        let channels = [
            channel("Spot Ink", SPOT_CHANNEL_MODE, 50),
            channel("alpha1", MASKED_AREAS_MODE, 50),
            channel("Alpha 2", SELECTED_AREAS_MODE, 30),
        ];
        let planes: Vec<Vec<u8>> = (0..3)
            .map(|c| (0..15).map(|i| (i * 17 + c * 40) as u8).collect())
            .collect();
        let block = alph_block(&channels, 3, width, height, |c, y, row| {
            row.clear();
            row.extend_from_slice(&planes[c][y * width..(y + 1) * width]);
            Some(())
        })
        .expect("a block");
        assert_eq!(&block[..8], &[0, 0, 0, 6, 0, 0, 0, 3]);
        assert_eq!(block.len() % 4, 0);
        let read = read_alph(&block, width, height).expect("parses");
        assert_eq!(read.len(), 3);
        for (i, r) in read.iter().enumerate() {
            assert_eq!(r.channel, channels[i], "channel {i}");
        }
        assert!(read[0].plane.is_none(), "a spot's pixels live elsewhere");
        assert_eq!(read[1].plane.as_deref(), Some(&planes[1][..]));
        assert_eq!(read[2].plane.as_deref(), Some(&planes[2][..]));
    }

    #[test]
    fn a_partial_rect_fills_the_background() {
        let mut masked = channel("a", MASKED_AREAS_MODE, 50);
        let mut data = Vec::new();
        for v in [1u32, 1, 2, 3] {
            data.extend_from_slice(&v.to_be_bytes());
        }
        data.extend_from_slice(&0u16.to_be_bytes());
        data.extend_from_slice(&[9, 8]);
        let plane = alpha_plane(&data, &masked, 4, 3).expect("a plane");
        assert_eq!(plane, [0, 0, 0, 0, 0, 9, 8, 0, 0, 0, 0, 0]);
        masked.info.mode = SELECTED_AREAS_MODE;
        let plane = alpha_plane(&data, &masked, 4, 3).expect("a plane");
        assert_eq!(plane[0], 255, "Selected Areas is white outside");
    }
}
