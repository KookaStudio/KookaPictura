//! Bounded, deterministic panorama planning for a new layered document.
//! ponytail: pairwise fits form an overlap tree without global adjustment.

mod geometry;
mod output;
#[cfg(test)]
mod tests;

use std::fmt;
use std::sync::atomic::{AtomicBool, AtomicU32, Ordering};

use pictura_core::{Document, Layer};
use pictura_filters::LensCorrectionParams;

use super::estimate::{
    apply_h, invert_h, ransac_homography, ransac_similarity, ransac_translation, score_overlap,
    Pair,
};
use super::features::{detect, match_corners};
use super::image::WorkImage;
use super::projection::Kind;
use geometry::{checked_bounds, multiply, Curved, Map, OutputBounds, IDENTITY};
#[cfg(test)]
use output::{apply_masks, output_document};

pub use output::source_layer;

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum Layout {
    Auto,
    Perspective,
    Cylindrical,
    Spherical,
    Collage,
    Reposition,
}

impl Layout {
    pub fn from_index(index: i32) -> Option<Self> {
        [
            Self::Auto,
            Self::Perspective,
            Self::Cylindrical,
            Self::Spherical,
            Self::Collage,
            Self::Reposition,
        ]
        .get(usize::try_from(index).ok()?)
        .copied()
    }

    fn curved(self) -> Option<Kind> {
        match self {
            Self::Cylindrical => Some(Kind::Cylindrical),
            Self::Spherical => Some(Kind::Spherical),
            _ => None,
        }
    }
}

#[derive(Debug)]
pub enum Error {
    Cancelled,
    Registration(String),
    Projection,
    OutputLimit,
}

impl fmt::Display for Error {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Self::Cancelled => f.write_str("Photomerge cancelled."),
            Self::Registration(name) => {
                write!(f, "Could not register {name} with the overlapping images.")
            }
            Self::Projection => {
                f.write_str("The selected projection cannot represent these images.")
            }
            Self::OutputLimit => f.write_str("The Photomerge output exceeds its supported size."),
        }
    }
}

impl std::error::Error for Error {}

pub struct Plan {
    layout: Layout,
    maps: Vec<Map>,
    bounds: OutputBounds,
    score: f64,
}

impl Plan {
    pub fn layout(&self) -> Layout {
        self.layout
    }

    pub fn canvas_pixels(&self) -> u64 {
        u64::from(self.bounds.width) * u64::from(self.bounds.height)
    }

    pub fn layer_pixels(&self) -> u64 {
        self.bounds.layer_pixels
    }

    pub fn seam_grid_cells(&self) -> u64 {
        output::seam_grid_cells(self.bounds.width, self.bounds.height)
    }
}

const MIN_MATCHES: usize = 8;
const FEATURE_LIMIT: usize = 256;
type Matrix = [f64; 9];

struct MatchSet {
    left: usize,
    right: usize,
    pairs: Vec<Pair>,
}

struct Edge {
    pair: usize,
    score: f64,
    inliers: usize,
    forward: Matrix,
    inverse: Matrix,
}

pub fn apply_lens(layer: &mut Layer, params: &LensCorrectionParams) -> bool {
    super::lens::apply(layer, params)
}

fn check(cancel: &AtomicBool) -> Result<(), Error> {
    if cancel.load(Ordering::Relaxed) {
        return Err(Error::Cancelled);
    }
    Ok(())
}

pub fn plan(
    layers: &[Layer],
    layout: Layout,
    cancel: &AtomicBool,
    progress: &AtomicU32,
) -> Result<Plan, Error> {
    if !(2..=12).contains(&layers.len()) {
        return Err(Error::OutputLimit);
    }

    let mut images = Vec::with_capacity(layers.len());
    let mut features = Vec::with_capacity(layers.len());
    for (index, layer) in layers.iter().enumerate() {
        check(cancel)?;
        let image = WorkImage::from_layer(layer, None)
            .ok_or_else(|| Error::Registration(layer.name.clone()))?;
        let mut corners = detect(&image);
        corners.truncate(FEATURE_LIMIT);
        images.push(image);
        features.push(corners);
        progress.store(
            200 + (100 * (index + 1) / layers.len()) as u32,
            Ordering::Relaxed,
        );
    }

    let mut matches = Vec::new();
    for left in 0..images.len() {
        for right in left + 1..images.len() {
            check(cancel)?;
            let backwards = match_corners(&features[right], &features[left]);
            let mut reciprocals = vec![None; features[right].len()];
            for (b, a) in backwards {
                reciprocals[b] = Some(a);
            }
            let pairs: Vec<Pair> = match_corners(&features[left], &features[right])
                .into_iter()
                .filter(|&(a, b)| reciprocals[b] == Some(a))
                .map(|(a, b)| {
                    let a = &features[left][a];
                    let b = &features[right][b];
                    Pair {
                        a: images[left].to_document(a.x, a.y),
                        b: images[right].to_document(b.x, b.y),
                    }
                })
                .collect();
            if pairs.len() >= MIN_MATCHES {
                matches.push(MatchSet { left, right, pairs });
            }
        }
        progress.store(
            300 + (150 * (left + 1) / layers.len()) as u32,
            Ordering::Relaxed,
        );
    }

    let make = |layout, score| choose_plan(layers, &images, &matches, layout, score, cancel);
    let result = if layout == Layout::Auto {
        let perspective = make(Layout::Perspective, true);
        check(cancel)?;
        let cylinder = make(Layout::Cylindrical, true);
        check(cancel)?;
        let ps = perspective.as_ref().ok().map(|plan| plan.score);
        let cs = cylinder.as_ref().ok().map(|plan| plan.score);
        if prefer_cylinder(ps, cs) {
            cylinder
        } else {
            perspective
        }
    } else {
        make(layout, false)
    };
    check(cancel)?;
    progress.store(550, Ordering::Relaxed);
    result
}

fn prefer_cylinder(perspective: Option<f64>, cylinder: Option<f64>) -> bool {
    cylinder.is_some_and(|score| perspective.is_none_or(|other| score > other + 0.000_001))
}

fn fit(layout: Layout, pairs: &[Pair], threshold: f64) -> Option<Matrix> {
    match layout {
        Layout::Reposition => ransac_translation(pairs, threshold),
        Layout::Collage => ransac_similarity(pairs, threshold),
        _ => ransac_homography(pairs, threshold),
    }?
    .homography()
}

fn candidates(
    matches: &[MatchSet],
    images: &[WorkImage],
    projections: &[Option<Curved>],
    layout: Layout,
    cancel: &AtomicBool,
) -> Result<Vec<Edge>, Error> {
    let mut edges = Vec::new();
    for (pair, set) in matches.iter().enumerate() {
        check(cancel)?;
        let (a, b) = (&images[set.left], &images[set.right]);
        let (pa, pb) = (projections[set.left], projections[set.right]);
        let pairs: Vec<Pair> = set
            .pairs
            .iter()
            .filter_map(|p| {
                Some(Pair {
                    a: geometry::project(pa, p.a.0, p.a.1)?,
                    b: geometry::project(pb, p.b.0, p.b.1)?,
                })
            })
            .collect();
        let threshold = 3.0 * a.scale.max(b.scale);
        let Some(forward) = fit(layout, &pairs, threshold) else {
            continue;
        };
        let Some(inverse) = invert_h(&forward) else {
            continue;
        };
        let mut left = geometry::Extent::empty();
        let mut right = geometry::Extent::empty();
        let mut inliers = 0;
        for (pair, original) in pairs.iter().zip(&set.pairs) {
            let Some((x, y)) = apply_h(&forward, pair.a.0, pair.a.1) else {
                continue;
            };
            if (x - pair.b.0).hypot(y - pair.b.1) <= threshold {
                left.include(original.a.0, original.a.1);
                right.include(original.b.0, original.b.1);
                inliers += 1;
            }
        }
        if inliers < MIN_MATCHES
            || inliers * 4 < pairs.len()
            || !left.spans(8.0 * a.scale)
            || !right.spans(8.0 * b.scale)
        {
            continue;
        }
        let Some(score) = score_pair(a, b, pa, pb, &forward, &inverse) else {
            continue;
        };
        edges.push(Edge {
            pair,
            score,
            inliers,
            forward,
            inverse,
        });
    }
    edges.sort_by(|a, b| {
        b.score
            .total_cmp(&a.score)
            .then_with(|| b.inliers.cmp(&a.inliers))
            .then_with(|| a.pair.cmp(&b.pair))
    });
    Ok(edges)
}

fn score_pair(
    a: &WorkImage,
    b: &WorkImage,
    pa: Option<Curved>,
    pb: Option<Curved>,
    forward: &Matrix,
    inverse: &Matrix,
) -> Option<f64> {
    fn one(
        reference: &WorkImage,
        moving: &WorkImage,
        from: Option<Curved>,
        to: Option<Curved>,
        matrix: &Matrix,
    ) -> Option<f64> {
        score_overlap(reference, moving, |x, y| {
            let (x, y) = reference.to_document(x, y);
            let (x, y) = geometry::project(from, x, y)?;
            let (x, y) = apply_h(matrix, x, y)?;
            let (x, y) = geometry::unproject(to, x, y)?;
            Some(moving.to_work(x, y))
        })
        .filter(|score| *score > 0.0)
    }
    Some((one(a, b, pa, pb, forward)? + one(b, a, pb, pa, inverse)?) * 0.5)
}

fn choose_plan(
    layers: &[Layer],
    images: &[WorkImage],
    matches: &[MatchSet],
    layout: Layout,
    score: bool,
    cancel: &AtomicBool,
) -> Result<Plan, Error> {
    let reference = layers.len() / 2;
    let foc = f64::from(
        layers[reference]
            .rect
            .width()
            .max(layers[reference].rect.height()),
    ) * 0.75;
    let projections: Vec<_> = layers
        .iter()
        .map(|layer| {
            layout.curved().map(|kind| Curved {
                kind,
                focal: foc,
                centre: (
                    f64::from(layer.rect.width()) * 0.5,
                    f64::from(layer.rect.height()) * 0.5,
                ),
            })
        })
        .collect();

    let edges = candidates(matches, images, &projections, layout, cancel)?;
    let mut trees = vec![None; layers.len()];
    trees[reference] = Some(IDENTITY);
    for _ in 1..layers.len() {
        check(cancel)?;
        let next = edges.iter().find_map(|edge| {
            let pair = &matches[edge.pair];
            match (trees[pair.left], trees[pair.right]) {
                (Some(left), None) => Some((pair.right, multiply(&left, &edge.inverse))),
                (None, Some(right)) => Some((pair.left, multiply(&right, &edge.forward))),
                _ => None,
            }
        });
        let Some((child, transform)) = next else {
            let missing = trees.iter().position(Option::is_none).unwrap_or(reference);
            return Err(Error::Registration(layers[missing].name.clone()));
        };
        trees[child] = Some(transform);
    }
    let maps = trees
        .into_iter()
        .zip(&projections)
        .map(|(h, curved)| Map::new(h.unwrap_or(IDENTITY), *curved).ok_or(Error::Projection))
        .collect::<Result<Vec<_>, _>>()?;
    let extents = maps
        .iter()
        .zip(layers)
        .map(|(map, layer)| map.bounds(layer.rect.width(), layer.rect.height()))
        .collect::<Result<Vec<_>, _>>()?;
    if let Some(kind) = layout.curved() {
        geometry::check_field(&extents, kind, foc)?;
    }
    let bounds = checked_bounds(&extents)?;

    let mut quality = 0.0;
    if score {
        for pair in matches {
            check(cancel)?;
            let (a, b) = (&maps[pair.left], &maps[pair.right]);
            let forward = multiply(&b.inv, &a.h);
            let inverse = multiply(&a.inv, &b.h);
            quality += score_pair(
                &images[pair.left],
                &images[pair.right],
                a.curved,
                b.curved,
                &forward,
                &inverse,
            )
            .unwrap_or(0.0);
        }
        quality /= matches.len().max(1) as f64;
    }
    Ok(Plan {
        layout,
        maps,
        bounds,
        score: quality,
    })
}

/// Render into a document after the caller admits the plan's output and work memory.
pub fn render(
    layers: &[Layer],
    plan: &Plan,
    blend: bool,
    cancel: &AtomicBool,
    progress: &AtomicU32,
) -> Result<Document, Error> {
    output::render(layers, plan, blend, cancel, progress)
}
