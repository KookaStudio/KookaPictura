//! `FixBadPixelsConstant` and `FixBadPixelsList`. A bad sample takes the
//! mean of its nearest good neighbours of the same colour. `ponytail:` the
//! mean approximates Adobe's unpublished interpolation.

use super::{Image, Reader, Rect, Sample};
use crate::dng::invalid;
use crate::error::PsdError;

const MAX_POINTS: usize = 1_000_000;
const MAX_RECTS: usize = 10_000;
/// The farthest a neighbour may be, in pixels.
const MAX_REACH: isize = 64;
/// How many times listed rectangles may cover the bounds, so overlapping
/// whole-image rectangles cannot multiply the marking work.
const MAX_COVER: usize = 4;

/// A green site's same-colour neighbours on a Bayer plane.
const GREEN: [(isize, isize); 8] = [
    (-1, -1),
    (1, -1),
    (-1, 1),
    (1, 1),
    (-2, 0),
    (2, 0),
    (0, -2),
    (0, 2),
];
/// A red or blue site's.
const RED_BLUE: [(isize, isize); 8] = [
    (-2, -2),
    (0, -2),
    (2, -2),
    (-2, 0),
    (2, 0),
    (-2, 2),
    (0, 2),
    (2, 2),
];
/// Any pixel's on a buffer of several planes.
const ADJACENT: [(isize, isize); 8] = [
    (-1, -1),
    (0, -1),
    (1, -1),
    (-1, 0),
    (1, 0),
    (-1, 1),
    (0, 1),
    (1, 1),
];

enum Marks {
    Constant(u32),
    List {
        /// `(x, y)`.
        points: Vec<(usize, usize)>,
        rects: Vec<Rect>,
    },
}

pub(super) struct BadPixels {
    /// The colour of `(0, 0)`: 0 red, 1 green on a red row, 2 green on a blue
    /// row, 3 blue.
    phase: u32,
    marks: Marks,
}

fn phase(p: &mut Reader) -> Result<u32, PsdError> {
    let phase = p.u32()?;
    if phase > 3 {
        return Err(invalid("BayerPhase"));
    }
    Ok(phase)
}

impl BadPixels {
    pub(super) fn read_constant(p: &mut Reader) -> Result<BadPixels, PsdError> {
        let constant = p.u32()?;
        Ok(BadPixels {
            phase: phase(p)?,
            marks: Marks::Constant(constant),
        })
    }

    pub(super) fn read_list(p: &mut Reader) -> Result<BadPixels, PsdError> {
        let phase = phase(p)?;
        let (points, rects) = (p.usize()?, p.usize()?);
        if points > MAX_POINTS || rects > MAX_RECTS {
            return Err(invalid("too many bad pixels"));
        }
        let points = (0..p.count(points, 8)?)
            .map(|_| {
                let row = p.usize()?;
                Ok((p.usize()?, row))
            })
            .collect::<Result<_, PsdError>>()?;
        let rects = (0..p.count(rects, 16)?)
            .map(|_| p.rect())
            .collect::<Result<_, _>>()?;
        Ok(BadPixels {
            phase,
            marks: Marks::List { points, rects },
        })
    }

    fn is_green(&self, x: usize, y: usize) -> bool {
        ((x + y) % 2 == 1) == (self.phase == 0 || self.phase == 3)
    }

    pub(super) fn apply<T: Sample>(
        &self,
        samples: &mut [T],
        image: Image,
        bounds: Rect,
    ) -> Result<(), PsdError> {
        let b = bounds.intersect(Rect::full(image.width, image.height));
        if b.is_empty() {
            return Ok(());
        }
        let spp = image.spp;
        if let Marks::List { rects, .. } = &self.marks {
            let area = |r: &Rect| {
                let r = r.intersect(b);
                r.width() * r.height()
            };
            if rects.iter().map(area).sum::<usize>() > MAX_COVER * b.width() * b.height() {
                return Err(invalid("bad pixel rectangles cover the image too often"));
            }
        }
        let mask = Mask::new(self, samples, image, b);
        let at = |x: usize, y: usize, p: usize| (y * image.width + x) * spp + p;
        let mut fixes: Vec<(usize, T)> = Vec::new();
        for (x, y, p) in mask.marked() {
            let base: &[(isize, isize)] = match (spp, self.is_green(x, y)) {
                (1, true) => &GREEN,
                (1, false) => &RED_BLUE,
                _ => &ADJACENT,
            };
            let reach = base.iter().map(|o| o.0.abs()).max().unwrap_or(1);
            let mut k = 1;
            while k * reach <= MAX_REACH {
                let (mut sum, mut n) = (0.0, 0usize);
                for &(dx, dy) in base {
                    let (nx, ny) = (x as isize + dx * k, y as isize + dy * k);
                    if nx < b.left as isize
                        || ny < b.top as isize
                        || nx >= b.right as isize
                        || ny >= b.bottom as isize
                    {
                        continue;
                    }
                    let (nx, ny) = (nx as usize, ny as usize);
                    if !mask.get(nx, ny, p) {
                        sum += samples[at(nx, ny, p)].unit();
                        n += 1;
                    }
                }
                if n > 0 {
                    fixes.push((at(x, y, p), T::from_unit(sum / n as f64)));
                    break;
                }
                k *= 2;
            }
        }
        for (i, v) in fixes {
            samples[i] = v;
        }
        Ok(())
    }
}

/// One bit per sample of the bounds: set when the sample is bad.
struct Mask {
    bits: Vec<u64>,
    bounds: Rect,
    spp: usize,
}

impl Mask {
    fn new<T: Sample>(bad: &BadPixels, samples: &[T], image: Image, b: Rect) -> Mask {
        let spp = image.spp;
        let mut mask = Mask {
            bits: vec![0; (b.width() * b.height() * spp).div_ceil(64)],
            bounds: b,
            spp,
        };
        match &bad.marks {
            Marks::Constant(c) => {
                for y in b.top..b.bottom {
                    for x in b.left..b.right {
                        for p in 0..spp {
                            if samples[(y * image.width + x) * spp + p].equals(*c) {
                                mask.set(x, y, p);
                            }
                        }
                    }
                }
            }
            Marks::List { points, rects } => {
                let points = points.iter().map(|&(x, y)| Rect {
                    top: y,
                    left: x,
                    bottom: y.saturating_add(1),
                    right: x.saturating_add(1),
                });
                for r in points.chain(rects.iter().copied()) {
                    let r = r.intersect(b);
                    for y in r.top..r.bottom {
                        for x in r.left..r.right {
                            (0..spp).for_each(|p| mask.set(x, y, p));
                        }
                    }
                }
            }
        }
        mask
    }

    fn index(&self, x: usize, y: usize, p: usize) -> usize {
        ((y - self.bounds.top) * self.bounds.width() + x - self.bounds.left) * self.spp + p
    }

    fn set(&mut self, x: usize, y: usize, p: usize) {
        let i = self.index(x, y, p);
        self.bits[i / 64] |= 1 << (i % 64);
    }

    fn get(&self, x: usize, y: usize, p: usize) -> bool {
        let i = self.index(x, y, p);
        self.bits[i / 64] & (1 << (i % 64)) != 0
    }

    /// Every bad sample as `(x, y, plane)`, in buffer order.
    fn marked(&self) -> impl Iterator<Item = (usize, usize, usize)> + '_ {
        let (w, spp) = (self.bounds.width(), self.spp);
        self.bits
            .iter()
            .enumerate()
            .flat_map(|(word, &bits)| {
                let mut rest = bits;
                std::iter::from_fn(move || {
                    let bit = rest.trailing_zeros() as usize;
                    (rest != 0).then(|| {
                        rest &= rest - 1;
                        word * 64 + bit
                    })
                })
            })
            .map(move |i| {
                let (pixel, p) = (i / spp, i % spp);
                (self.bounds.left + pixel % w, self.bounds.top + pixel / w, p)
            })
    }
}
