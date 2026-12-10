//! `OpcodeList2` (#1796): the opcodes a DNG applies to its raw image once it
//! has been mapped to linear reference values, that is the normalized 16-bit
//! active-area plane. Lossy DNGs carry their decoding curve here as
//! `MapPolynomial` opcodes.
//!
//! Built from the DNG 1.4 specification, chapter 7 (Opcode List Processing).
//! `ponytail:` only `MapTable` and `MapPolynomial` are applied; every other
//! opcode (gain maps, lens corrections, bad-pixel fixes) is skipped, as the
//! readers did before (#1814).

use rayon::prelude::*;

use super::{invalid, Tags};
use crate::error::PsdError;

const OPCODE_LIST_2: u16 = 51009;
const MAP_TABLE: u32 = 7;
const MAP_POLYNOMIAL: u32 = 8;
/// The specification's ceiling on a polynomial's degree.
const MAX_DEGREE: u32 = 8;
/// Map opcodes one list may hold: each builds a 128 KiB lookup, and real
/// files carry one per plane.
const MAX_MAPS: usize = 64;

/// One map opcode: which samples it reaches and the 16-bit lookup it applies.
struct MapOp {
    top: usize,
    left: usize,
    bottom: usize,
    right: usize,
    plane: usize,
    planes: usize,
    row_pitch: usize,
    col_pitch: usize,
    lut: Vec<u16>,
}

/// Big-endian reads over an opcode list; every opcode list is big-endian.
struct Reader<'a> {
    bytes: &'a [u8],
    at: usize,
}

impl Reader<'_> {
    fn take(&mut self, n: usize) -> Result<&[u8], PsdError> {
        let end = self.at.checked_add(n).ok_or(PsdError::Truncated)?;
        let out = self.bytes.get(self.at..end).ok_or(PsdError::Truncated)?;
        self.at = end;
        Ok(out)
    }

    fn u32(&mut self) -> Result<u32, PsdError> {
        Ok(u32::from_be_bytes(self.take(4)?.try_into().unwrap()))
    }

    fn usize(&mut self) -> Result<usize, PsdError> {
        Ok(self.u32()? as usize)
    }
}

/// The 65536-entry lookup of `Σ cᵢ xⁱ` over `x = v / 65535`, clipped to 0–1.
fn polynomial_lut(coefficients: &[f64]) -> Vec<u16> {
    (0..=65535u32)
        .map(|v| {
            let x = v as f64 / 65535.0;
            let y = coefficients.iter().rev().fold(0.0, |acc, &c| acc * x + c);
            (y.clamp(0.0, 1.0) * 65535.0).round() as u16
        })
        .collect()
}

/// A table's lookup: values past its end take its last entry.
fn table_lut(table: &[u16]) -> Vec<u16> {
    (0..=65535usize)
        .map(|v| table[v.min(table.len() - 1)])
        .collect()
}

fn parse(list: &[u8]) -> Result<Vec<MapOp>, PsdError> {
    let mut r = Reader { bytes: list, at: 0 };
    let count = r.u32()?;
    let mut ops = Vec::new();
    for _ in 0..count {
        let id = r.u32()?;
        let _version = r.u32()?;
        let _flags = r.u32()?;
        let len = r.usize()?;
        let params = r.take(len)?;
        if id != MAP_TABLE && id != MAP_POLYNOMIAL {
            continue;
        }
        if ops.len() == MAX_MAPS {
            return Err(invalid("too many map opcodes"));
        }
        let mut p = Reader {
            bytes: params,
            at: 0,
        };
        let (top, left, bottom, right) = (p.usize()?, p.usize()?, p.usize()?, p.usize()?);
        let (plane, planes) = (p.usize()?, p.usize()?);
        let (row_pitch, col_pitch) = (p.usize()?, p.usize()?);
        if row_pitch == 0 || col_pitch == 0 {
            return Err(invalid("opcode pitch of zero"));
        }
        let lut = if id == MAP_TABLE {
            let size = p.usize()?;
            if size == 0 {
                return Err(invalid("empty MapTable"));
            }
            let table: Vec<u16> = p
                .take(size.checked_mul(2).ok_or(PsdError::Truncated)?)?
                .as_chunks::<2>()
                .0
                .iter()
                .map(|&b| u16::from_be_bytes(b))
                .collect();
            table_lut(&table)
        } else {
            let degree = p.u32()?;
            if degree > MAX_DEGREE {
                return Err(invalid("MapPolynomial degree"));
            }
            let coefficients: Vec<f64> = (0..=degree)
                .map(|_| Ok(f64::from_be_bytes(p.take(8)?.try_into().unwrap())))
                .collect::<Result<_, PsdError>>()?;
            polynomial_lut(&coefficients)
        };
        ops.push(MapOp {
            top,
            left,
            bottom,
            right,
            plane,
            planes,
            row_pitch,
            col_pitch,
            lut,
        });
    }
    Ok(ops)
}

/// Applies the raw IFD's `OpcodeList2` maps to `samples`, a `width × height`
/// plane of `spp` interleaved samples whose origin is the active area's.
pub(super) fn apply_list2(
    tags: &Tags,
    samples: &mut [u16],
    (width, height): (usize, usize),
    spp: usize,
) -> Result<(), PsdError> {
    let Some(entry) = tags.ifd.get(OPCODE_LIST_2) else {
        return Ok(());
    };
    for op in parse(tags.tiff.raw(entry))? {
        apply(&op, samples, (width, height), spp);
    }
    Ok(())
}

fn apply(op: &MapOp, samples: &mut [u16], (width, height): (usize, usize), spp: usize) {
    let (bottom, right) = (op.bottom.min(height), op.right.min(width));
    let first_plane = op.plane.min(spp);
    let last_plane = op.plane.saturating_add(op.planes).min(spp);
    if op.top >= bottom || op.left >= right || first_plane >= last_plane {
        return;
    }
    samples
        .par_chunks_mut(width * spp)
        .enumerate()
        .skip(op.top)
        .take(bottom - op.top)
        .filter(|(y, _)| (y - op.top).is_multiple_of(op.row_pitch))
        .for_each(|(_, row)| {
            for x in (op.left..right).step_by(op.col_pitch) {
                for s in &mut row[x * spp + first_plane..x * spp + last_plane] {
                    *s = op.lut[*s as usize];
                }
            }
        });
}

#[cfg(test)]
mod tests {
    use super::*;

    fn list(ops: &[(u32, u32, Vec<u8>)]) -> Vec<u8> {
        let mut out = (ops.len() as u32).to_be_bytes().to_vec();
        for (id, flags, params) in ops {
            for v in [*id, 0x0104_0000, *flags, params.len() as u32] {
                out.extend(v.to_be_bytes());
            }
            out.extend(params);
        }
        out
    }

    fn header(area: [u32; 4], plane: u32, planes: u32, pitch: [u32; 2]) -> Vec<u8> {
        area.iter()
            .chain(&[plane, planes])
            .chain(&pitch)
            .flat_map(|v| v.to_be_bytes())
            .collect()
    }

    fn polynomial(area: [u32; 4], plane: u32, pitch: [u32; 2], c: &[f64]) -> Vec<u8> {
        let mut p = header(area, plane, 1, pitch);
        p.extend((c.len() as u32 - 1).to_be_bytes());
        c.iter().for_each(|v| p.extend(v.to_be_bytes()));
        p
    }

    #[test]
    fn polynomial_maps_its_plane_and_clips() {
        // A 2 × 2 RGB plane; x² on green only, then 2x on blue, clipped at 1.
        let ops = parse(&list(&[
            (
                MAP_POLYNOMIAL,
                0,
                polynomial([0, 0, 2, 2], 1, [1, 1], &[0.0, 0.0, 1.0]),
            ),
            (
                MAP_POLYNOMIAL,
                0,
                polynomial([0, 0, 2, 2], 2, [1, 1], &[0.0, 2.0]),
            ),
            (99, 1, vec![1, 2, 3]),
        ]))
        .unwrap();
        assert_eq!(ops.len(), 2, "unknown opcodes are skipped");
        let half = 32768u16;
        let mut samples = vec![half; 12];
        ops.iter().for_each(|op| apply(op, &mut samples, (2, 2), 3));
        let squared = ((32768.0f64 / 65535.0).powi(2) * 65535.0).round() as u16;
        for px in samples.as_chunks::<3>().0 {
            assert_eq!(*px, [half, squared, 65535]);
        }
    }

    #[test]
    fn area_and_pitch_limit_the_samples() {
        let ops = parse(&list(&[(
            MAP_POLYNOMIAL,
            0,
            polynomial([1, 1, 9, 9], 0, [2, 3], &[0.0, 0.5]),
        )]))
        .unwrap();
        let mut samples = vec![1000u16; 16];
        apply(&ops[0], &mut samples, (4, 4), 1);
        let mapped: Vec<usize> = (0..16).filter(|&i| samples[i] == 500).collect();
        // Rows 1 and 3, columns 1 (and 4, past the plane).
        assert_eq!(mapped, vec![5, 13]);
    }

    #[test]
    fn table_clamps_past_its_end() {
        let mut params = header([0, 0, 1, 3], 0, 1, [1, 1]);
        params.extend(3u32.to_be_bytes());
        [10u16, 20, 30]
            .iter()
            .for_each(|v| params.extend(v.to_be_bytes()));
        let ops = parse(&list(&[(MAP_TABLE, 0, params)])).unwrap();
        let mut samples = vec![0u16, 1, 60000];
        apply(&ops[0], &mut samples, (3, 1), 1);
        assert_eq!(samples, vec![10, 20, 30]);
    }

    #[test]
    fn malformed_lists_are_refused() {
        assert!(parse(&[0, 0, 0, 1]).is_err(), "a missing opcode");
        let short = polynomial([0, 0, 1, 1], 0, [1, 1], &[0.0, 1.0]);
        let mut cut = list(&[(MAP_POLYNOMIAL, 0, short)]);
        cut.truncate(cut.len() - 3);
        assert!(parse(&cut).is_err(), "a truncated opcode");
        let zero = polynomial([0, 0, 1, 1], 0, [0, 1], &[0.0, 1.0]);
        assert!(
            parse(&list(&[(MAP_POLYNOMIAL, 0, zero)])).is_err(),
            "a zero pitch"
        );
        let mut deep = header([0, 0, 1, 1], 0, 1, [1, 1]);
        deep.extend(9u32.to_be_bytes());
        deep.extend(vec![0u8; 80]);
        assert!(
            parse(&list(&[(MAP_POLYNOMIAL, 0, deep)])).is_err(),
            "degree 9"
        );
        let one = polynomial([0, 0, 1, 1], 0, [1, 1], &[0.0, 1.0]);
        let many: Vec<_> = (0..=MAX_MAPS)
            .map(|_| (MAP_POLYNOMIAL, 0, one.clone()))
            .collect();
        assert!(parse(&list(&many)).is_err(), "too many maps");
    }
}
