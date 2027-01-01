//! Which images an OpenEXR file holds, and which of them are opened (#2068).
//! Everything here is decided from the headers, before any chunk is read.

use std::collections::{BTreeMap, HashMap, HashSet};

use exr::math::Vec2;
use exr::meta::header::Header;
use exr::meta::BlockDescription;
use pictura_core::PsdRect;

use super::read::{invalid, unsupported};
use super::{luma_chroma, subsampled};
use crate::budget::DecodeBudget;
use crate::error::PsdError;
use crate::probe::ImageBudget;

/// The bytes charged for an extra layer besides its planes, so that a header full of
/// tiny images is bounded too.
const LAYER_BYTES: usize = 4096;

/// The most layers a document may hold, as in Photoshop.
const MAX_LAYERS: usize = 8000;

/// The channels of one part that make up an image, as indices into its
/// channel list.
pub(super) struct Selection {
    pub(super) part: usize,
    /// The part's or layer's name; `None` when the file gives none.
    pub(super) name: Option<String>,
    /// Three entries for RGB, one for luminance; `None` reads as 0.
    pub(super) colours: Vec<Option<usize>>,
    /// Whether the three colours are `Y`, `RY` and `BY`.
    pub(super) luma_chroma: bool,
    pub(super) alpha: Option<usize>,
}

impl Selection {
    /// The image whose channels `find` gives by their unprefixed names.
    /// `partial` accepts an RGB image without all three colours. A `Y` beside an
    /// `X` is part of a vector, unless `vectors` accepts it as luminance.
    fn new(
        part: usize,
        partial: bool,
        vectors: bool,
        find: impl Fn(&str) -> Option<usize>,
    ) -> Option<Self> {
        let mut colours: Vec<_> = ["R", "G", "B"].iter().map(|c| find(c)).collect();
        let present = colours.iter().flatten().count();
        let mut luma_chroma = false;
        if present < if partial { 1 } else { 3 } {
            if !vectors && find("X").is_some() {
                return None;
            }
            colours = vec![Some(find("Y")?)];
            let chroma = ["RY", "BY"].map(&find);
            luma_chroma = chroma.iter().any(Option::is_some);
            if luma_chroma {
                colours.extend(chroma);
            }
        }
        Some(Self {
            part,
            name: None,
            colours,
            luma_chroma,
            alpha: find("A"),
        })
    }

    /// The channels to decode, colours first.
    pub(super) fn stored(&self) -> Vec<usize> {
        self.colours
            .iter()
            .flatten()
            .chain(&self.alpha)
            .copied()
            .collect()
    }

    /// The factor the chroma is subsampled by, 1 or 2. Every other channel of
    /// the image has to be at full resolution.
    pub(super) fn chroma_step(&self, header: &Header) -> Result<usize, PsdError> {
        let sampling = |i: usize| header.channels.list[i].sampling;
        let chroma: Vec<usize> = match self.luma_chroma {
            true => self.colours[1..].iter().flatten().copied().collect(),
            false => Vec::new(),
        };
        let step = chroma.first().map_or(Vec2(1, 1), |&i| sampling(i));
        let supported = matches!(step, Vec2(1, 1) | Vec2(2, 2))
            && self.stored().into_iter().all(|i| {
                sampling(i)
                    == if chroma.contains(&i) {
                        step
                    } else {
                        Vec2(1, 1)
                    }
            });
        if supported {
            Ok(step.0)
        } else {
            Err(unsupported("OpenEXR images with this channel subsampling"))
        }
    }
}

/// The images to open and what is left behind.
pub(super) struct Plan {
    /// The main image, then the others in file order.
    pub(super) images: Vec<Selection>,
    /// The parts, layers and channels that are not opened, for the user.
    pub(super) left_out: Vec<String>,
}

/// Choose the images to open, the main one alone unless `all`. A main image
/// that cannot be opened is an error; any other is left out.
pub(super) fn plan(
    headers: &mut [Header],
    factors: &subsampled::Factors,
    budget: ImageBudget,
    all: bool,
) -> Result<Plan, PsdError> {
    check_blocks(headers, budget)?;
    let mut images = find_images(headers, false);
    if images.is_empty() {
        images = find_images(headers, true);
        images.truncate(1);
    }
    if images.is_empty() {
        return Err(unsupported(
            "OpenEXR files without an RGB or luminance image",
        ));
    }
    let mut unopened = if all { Vec::new() } else { images.split_off(1) };

    let mut refused: Vec<(Selection, String)> = Vec::new();
    let mut parts: HashMap<usize, Result<(), String>> = HashMap::new();
    let mut charges = Charges::new(budget);
    let mut opened: Vec<Selection> = Vec::new();
    for (i, image) in images.into_iter().enumerate() {
        let part = image.part;
        let checked = match parts.get(&part) {
            Some(Err(reason)) => Err(unsupported(reason)),
            Some(Ok(())) => Ok(()),
            None if factors.is_empty() => Ok(()),
            None => subsampled::restore(headers, factors, part),
        };
        parts
            .entry(part)
            .or_insert_with(|| checked.as_ref().copied().map_err(reason));
        let header = &headers[part];
        let checked = checked
            .and_then(|()| image.chroma_step(header))
            .and_then(|_| windows(header, budget))
            .and_then(|(canvas, rect)| {
                if opened.len() == MAX_LAYERS {
                    return Err(unsupported("too many layers"));
                }
                charges.add(&image, canvas, rect, i == 0).map_err(|error| {
                    if i == 0 {
                        error
                    } else {
                        unsupported("too large")
                    }
                })
            });
        match checked {
            Ok(()) => opened.push(image),
            Err(error) if i == 0 => return Err(error),
            Err(error) => refused.push((image, reason(&error))),
        }
    }

    let mut left_out = refusals(&refused);
    unopened.extend(refused.into_iter().map(|(image, _)| image));
    let accounted: HashSet<(usize, usize)> = opened
        .iter()
        .chain(&unopened)
        .flat_map(|image| image.stored().into_iter().map(|c| (image.part, c)))
        .collect();
    let mut channels = Vec::new();
    for (part, header) in headers.iter().enumerate() {
        for (i, channel) in header.channels.list.iter().enumerate() {
            if !accounted.contains(&(part, i)) {
                channels.push(qualified(headers, part, &channel.name.to_string()));
            }
        }
    }
    left_out.extend(listed("channel", &channels, ""));
    Ok(Plan {
        images: opened,
        left_out,
    })
}

/// Every image of the file: the main one, which is the first unprefixed image
/// or else the first of all, then the others in file order. `vectors` takes the
/// `Y` of an unprefixed vector for luminance, for a file with nothing else.
fn find_images(headers: &[Header], vectors: bool) -> Vec<Selection> {
    let mut images = Vec::new();
    let mut main = None;
    for (part, header) in headers.iter().enumerate() {
        let mut unprefixed = HashMap::new();
        let mut layers: BTreeMap<usize, HashMap<String, usize>> = BTreeMap::new();
        let mut first_of = HashMap::new();
        for (i, channel) in header.channels.list.iter().enumerate() {
            let name = channel.name.to_string();
            let (group, channel) = match name.rsplit_once('.') {
                Some((prefix, channel)) => {
                    let first = *first_of.entry(prefix.to_string()).or_insert(i);
                    (layers.entry(first).or_default(), channel)
                }
                None => (&mut unprefixed, name.as_str()),
            };
            group.entry(channel.to_string()).or_insert(i);
        }
        if let Some(mut image) = Selection::new(part, true, vectors, |c| unprefixed.get(c).copied())
        {
            image.name = part_name(header);
            main.get_or_insert(images.len());
            images.push(image);
        }
        for (first, group) in layers {
            if let Some(mut image) = Selection::new(part, false, false, |c| group.get(c).copied()) {
                let name = header.channels.list[first].name.to_string();
                let prefix = name.rsplit_once('.').map_or("", |(prefix, _)| prefix);
                image.name = Some(qualified(headers, part, prefix)).filter(|n| !n.is_empty());
                images.push(image);
            }
        }
    }
    if let Some(main) = main {
        images[..=main].rotate_right(1);
    }
    images
}

fn part_name(header: &Header) -> Option<String> {
    let name = header.own_attributes.layer_name.as_ref()?.to_string();
    (!name.is_empty()).then_some(name)
}

/// `name` led by its part's name when the file has several parts, unless it
/// already is.
fn qualified(headers: &[Header], part: usize, name: &str) -> String {
    match part_name(&headers[part]) {
        Some(part) if name.is_empty() => part,
        Some(part)
            if headers.len() > 1
                && name != part
                && !name
                    .strip_prefix(&part)
                    .is_some_and(|rest| rest.starts_with('.')) =>
        {
            format!("{part}.{name}")
        }
        _ => name.to_string(),
    }
}

fn reason(error: &PsdError) -> String {
    match error {
        PsdError::Unsupported(what) | PsdError::Invalid(what) => what.clone(),
        other => other.to_string(),
    }
}

/// The layers that are not opened, listed by the reason.
pub(super) fn refusals(refused: &[(Selection, String)]) -> Vec<String> {
    let mut groups: BTreeMap<&str, Vec<String>> = BTreeMap::new();
    for (image, reason) in refused {
        let name = image.name.clone().unwrap_or_else(|| "unnamed".into());
        groups.entry(reason).or_default().push(name);
    }
    groups
        .into_iter()
        .filter_map(|(reason, names)| listed("layer", &names, &format!(" ({reason})")))
        .collect()
}

/// `names` as "layers a, b and 3 more"; `None` when there are none.
fn listed(what: &str, names: &[String], reason: &str) -> Option<String> {
    const SHOWN: usize = 6;
    if names.is_empty() {
        return None;
    }
    let plural = if names.len() == 1 { "" } else { "s" };
    let shown = names[..names.len().min(SHOWN)].join(", ");
    let more = match names.len().saturating_sub(SHOWN) {
        0 => String::new(),
        more => format!(" and {more} more"),
    };
    Some(format!("{what}{plural} {shown}{more}{reason}"))
}

/// The canvas size and the layer rectangle on it: the display window and the
/// data window relative to it.
pub(super) fn windows(
    header: &Header,
    budget: ImageBudget,
) -> Result<((u32, u32), PsdRect), PsdError> {
    let display = header.shared_attributes.display_window;
    let side = |v: usize| {
        u32::try_from(v)
            .ok()
            .filter(|v| *v > 0 && *v <= budget.max_dimension)
            .ok_or_else(|| unsupported("OpenEXR image dimensions"))
    };
    let canvas = (side(display.size.0)?, side(display.size.1)?);
    let (width, height) = (side(header.layer_size.0)?, side(header.layer_size.1)?);
    let origin = header.own_attributes.layer_position;
    let edge = |data: i32, display: i32, size: u32| {
        let start = i64::from(data) - i64::from(display);
        let end = start + i64::from(size);
        Some((i32::try_from(start).ok()?, i32::try_from(end).ok()?))
    };
    let position = display.position;
    let horizontal = edge(origin.0, position.0, width);
    let vertical = edge(origin.1, position.1, height);
    let (Some((left, right)), Some((top, bottom))) = (horizontal, vertical) else {
        return Err(invalid("damaged OpenEXR file: data window"));
    };
    Ok((
        canvas,
        PsdRect {
            top,
            left,
            bottom,
            right,
        },
    ))
}

/// Refuse a block over the budget before any chunk is read. Every part's
/// blocks are read, so every part's block size counts.
fn check_blocks(headers: &[Header], budget: ImageBudget) -> Result<(), PsdError> {
    for header in headers {
        if header.deep {
            return Err(unsupported("deep OpenEXR images"));
        }
        let (width, rows) = match header.blocks {
            BlockDescription::ScanLines => (
                header.layer_size.0,
                header.compression.scan_lines_per_block(),
            ),
            BlockDescription::Tiles(tiles) => (tiles.tile_size.0, tiles.tile_size.1),
        };
        DecodeBudget::new(budget).charge(
            "OpenEXR block",
            &[width, rows, header.channels.bytes_per_pixel],
        )?;
    }
    Ok(())
}

/// What the opened images cost as a Grayscale and as an RGB document. Every
/// layer has the document's channels, so the first colour image makes the
/// luminance ones RGB as well; `None` once they no longer fit.
struct Charges {
    gray: Option<DecodeBudget>,
    rgb: Option<DecodeBudget>,
    colour: bool,
}

impl Charges {
    fn new(budget: ImageBudget) -> Self {
        let empty = Some(DecodeBudget::new(budget));
        Self {
            gray: empty.clone(),
            rgb: empty,
            colour: false,
        }
    }

    /// Charge an image, and the canvas with the main one. An error leaves the
    /// charges as they were.
    fn add(
        &mut self,
        image: &Selection,
        canvas: (u32, u32),
        rect: PsdRect,
        main: bool,
    ) -> Result<(), PsdError> {
        let colour = self.colour || image.colours.len() > 1;
        let canvas = main.then_some([canvas.0 as usize, canvas.1 as usize]);
        let layer = [rect.width() as usize, rect.height() as usize];
        let charged = |charge: &Option<DecodeBudget>, colours| {
            let mut charge = charge
                .clone()
                .ok_or_else(|| unsupported("OpenEXR image size"))?;
            if !main {
                charge.charge("OpenEXR layer", &[LAYER_BYTES])?;
            }
            // Per pixel and channel: 4 bytes of float and 1 of the 8-bit copy.
            for [width, height] in canvas.into_iter().chain([layer]) {
                for _ in 0..=colours {
                    charge.charge("OpenEXR plane", &[width, height, 5])?;
                }
            }
            if image.luma_chroma {
                charge.charge(
                    "OpenEXR chroma",
                    &[layer[0], layer[1], luma_chroma::SCRATCH_BYTES],
                )?;
            }
            Ok::<_, PsdError>(charge)
        };
        let rgb = charged(&self.rgb, 3);
        if colour {
            self.rgb = Some(rgb?);
            self.gray = None;
        } else {
            self.gray = Some(charged(&self.gray, 1)?);
            self.rgb = rgb.ok();
        }
        self.colour = colour;
        Ok(())
    }
}
