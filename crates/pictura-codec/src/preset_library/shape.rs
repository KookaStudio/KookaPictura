use super::Shape;
use pictura_core::path::Subpath;
use pictura_core::VectorFillRule;

/// Pictura-authored shape rule and original dimensions, carried by a native preset.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct ShapeMetadata {
    pub rule: VectorFillRule,
    pub width: f64,
    pub height: f64,
}

impl ShapeMetadata {
    pub fn encode(self) -> Option<Vec<u8>> {
        if !self.width.is_finite()
            || !self.height.is_finite()
            || self.width <= 0.0
            || self.height <= 0.0
        {
            return None;
        }
        let mut bytes = b"KPSH\x01".to_vec();
        bytes.push(match self.rule {
            VectorFillRule::EvenOdd => 0,
            VectorFillRule::NonZero => 1,
        });
        bytes.extend_from_slice(&self.width.to_be_bytes());
        bytes.extend_from_slice(&self.height.to_be_bytes());
        Some(bytes)
    }

    pub fn decode(bytes: &[u8]) -> Option<Self> {
        if bytes.len() != 22 || &bytes[..5] != b"KPSH\x01" {
            return None;
        }
        let rule = match bytes[5] {
            0 => VectorFillRule::EvenOdd,
            1 => VectorFillRule::NonZero,
            _ => return None,
        };
        let width = f64::from_be_bytes(bytes[6..14].try_into().ok()?);
        let height = f64::from_be_bytes(bytes[14..22].try_into().ok()?);
        (width.is_finite() && height.is_finite() && width > 0.0 && height > 0.0).then_some(Self {
            rule,
            width,
            height,
        })
    }
}

impl Shape {
    /// Encode paths translated into their design box as standard path records.
    /// Coordinates are quantized to 8.24 fractions of each box dimension.
    pub fn from_paths(width: u32, height: u32, paths: &[Subpath]) -> Option<Self> {
        let right = i32::try_from(width).ok()?;
        let bottom = i32::try_from(height).ok()?;
        if width == 0 || height == 0 || paths.is_empty() {
            return None;
        }
        let fixed = |v: f64, extent: u32| (v / f64::from(extent) * 16_777_216.0).round();
        let valid = |v: f64, extent: u32| {
            let n = fixed(v, extent);
            v.is_finite()
                && (-16.0..16.0).contains(&(v / f64::from(extent)))
                && (-268_435_456.0..268_435_456.0).contains(&n)
        };
        for path in paths {
            if path.points.len() < 2 || path.points.len() > u16::MAX as usize {
                return None;
            }
            for point in &path.points {
                for (x, y) in [Some(point.anchor), point.in_handle, point.out_handle]
                    .into_iter()
                    .flatten()
                {
                    if !valid(x, width) || !valid(y, height) {
                        return None;
                    }
                }
                for (x, y) in [point.in_handle, point.out_handle].into_iter().flatten() {
                    let dx = (fixed(x, width) - fixed(point.anchor.0, width)).abs()
                        * f64::from(width)
                        / 16_777_216.0;
                    let dy = (fixed(y, height) - fixed(point.anchor.1, height)).abs()
                        * f64::from(height)
                        / 16_777_216.0;
                    if dx <= 1e-6 && dy <= 1e-6 {
                        return None;
                    }
                }
            }
        }
        let mut path_records = Vec::new();
        crate::vector_mask::encode_standard_path_records(paths, width, height, &mut path_records);
        Some(Self {
            bounds: [0, 0, bottom, right],
            path_records,
        })
    }

    /// Standard path records use even-odd; a full initial fill is unsupported here.
    pub fn fill_rule(&self) -> Option<VectorFillRule> {
        let (records, remainder) = self.path_records.as_chunks::<26>();
        if !remainder.is_empty() {
            return None;
        }
        let mut records = records.iter();
        let mut saw_path = false;
        while let Some(record) = records.next() {
            match u16::from_be_bytes([record[0], record[1]]) {
                0 | 3 => {
                    saw_path = true;
                    let count = u16::from_be_bytes([record[2], record[3]]) as usize;
                    for _ in 0..count {
                        let knot = records.next()?;
                        if !matches!(u16::from_be_bytes([knot[0], knot[1]]), 1 | 2 | 4 | 5) {
                            return None;
                        }
                    }
                }
                6 | 7 => {}
                8 if record[2] == 0 && record[3] == 0 => {}
                _ => return None,
            }
        }
        saw_path.then_some(VectorFillRule::EvenOdd)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use pictura_core::path::PathPoint;

    #[test]
    fn shape_from_paths_preserves_curves_and_rule() {
        let point = |x, y, handle| PathPoint {
            anchor: (x, y),
            in_handle: None,
            out_handle: handle,
            smooth: false,
        };
        let paths = vec![
            Subpath {
                points: vec![
                    point(0.0, 0.0, Some((8.0, 0.0))),
                    point(20.0, 0.0, None),
                    point(20.0, 20.0, None),
                    point(0.0, 20.0, None),
                ],
                closed: true,
            },
            Subpath {
                points: vec![
                    point(5.0, 5.0, None),
                    point(5.0, 15.0, None),
                    point(15.0, 15.0, None),
                    point(15.0, 5.0, None),
                ],
                closed: true,
            },
        ];
        let shape = Shape::from_paths(20, 20, &paths).unwrap();
        assert_eq!(shape.fill_rule(), Some(VectorFillRule::EvenOdd));
        let decoded = shape.paths().unwrap();
        assert_eq!(decoded.len(), paths.len());
        for (actual, expected) in decoded.iter().zip(&paths) {
            assert_eq!(actual.closed, expected.closed);
            assert_eq!(actual.points.len(), expected.points.len());
            for (a, b) in actual.points.iter().zip(&expected.points) {
                assert!((a.anchor.0 - b.anchor.0).abs() <= 20.0 / 33_554_432.0 + 1e-6);
                assert!((a.anchor.1 - b.anchor.1).abs() <= 20.0 / 33_554_432.0 + 1e-6);
                match (a.out_handle, b.out_handle) {
                    (Some(a), Some(b)) => {
                        assert!((a.0 - b.0).abs() <= 20.0 / 33_554_432.0 + 1e-6);
                        assert!((a.1 - b.1).abs() <= 20.0 / 33_554_432.0 + 1e-6);
                    }
                    (None, None) => {}
                    _ => panic!("outgoing handle changed"),
                }
            }
        }
        let mut initial_fill = shape.clone();
        initial_fill
            .path_records
            .splice(26..26, [0, 8, 0, 1].into_iter().chain([0; 22]));
        assert_eq!(initial_fill.fill_rule(), None);
        assert!(Shape::from_paths(0, 20, &paths).is_none());
    }

    #[test]
    fn native_shape_metadata_round_trips() {
        use crate::preset_library::{
            decode, encode_native, Format, Kind, Library, Payload, Preset,
        };
        let metadata = ShapeMetadata {
            rule: VectorFillRule::NonZero,
            width: 23.5,
            height: 17.25,
        };
        let paths = vec![Subpath {
            points: vec![
                PathPoint {
                    anchor: (0.0, 0.0),
                    in_handle: None,
                    out_handle: None,
                    smooth: false,
                },
                PathPoint {
                    anchor: (10.0, 10.0),
                    in_handle: None,
                    out_handle: None,
                    smooth: false,
                },
            ],
            closed: false,
        }];
        let preset = Preset {
            name: "Curve".into(),
            opaque: metadata.encode().unwrap(),
            payload: Payload::Shape(Shape::from_paths(24, 18, &paths).unwrap()),
        };
        let bytes = encode_native(&Library {
            kind: Kind::CustomShapes,
            entries: vec![preset],
        })
        .unwrap();
        let decoded = decode(Kind::CustomShapes, Format::Native, &bytes)
            .unwrap()
            .library;
        assert_eq!(
            ShapeMetadata::decode(&decoded.entries[0].opaque),
            Some(metadata)
        );
        assert_eq!(ShapeMetadata::decode(b"unknown"), None);
    }

    #[test]
    fn shape_path_coordinate_limits() {
        let shape = |x: f64, handle: Option<(f64, f64)>| {
            vec![Subpath {
                points: vec![
                    PathPoint {
                        anchor: (x, 0.0),
                        in_handle: None,
                        out_handle: handle,
                        smooth: false,
                    },
                    PathPoint {
                        anchor: (0.0, 1.0),
                        in_handle: None,
                        out_handle: None,
                        smooth: false,
                    },
                ],
                closed: false,
            }]
        };
        assert!(Shape::from_paths(1, 1, &shape(-16.0, None)).is_some());
        assert!(Shape::from_paths(1, 1, &shape(16.0 - 1.0 / 16_777_216.0, None)).is_some());
        assert!(Shape::from_paths(1, 1, &shape(16.0, None)).is_none());
        assert!(Shape::from_paths(1, 1, &shape(-16.0 - 1.0 / 16_777_216.0, None)).is_none());
        assert!(Shape::from_paths(1, 1, &shape(-16.0 - 1e-10, None)).is_none());
        assert!(Shape::from_paths(1, 1, &shape(0.0, Some((16.0, 0.0)))).is_none());
        assert!(Shape::from_paths(1, 1, &shape(f64::NAN, None)).is_none());
        assert!(Shape::from_paths(1, 1, &shape(0.0, Some((1e-9, 0.0)))).is_none());
    }
}
