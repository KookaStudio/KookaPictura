//! Non-destructive Camera Raw tool state carried with the Pictura Raw
//! settings: rotate, crop/straighten, spot removal, red eye and local
//! adjustments. Serialized as one compact text value so the bridge, Fltr
//! codec and `crs:` XMP stay string-valued and forward compatible.

/// Spot removal mode.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum RawSpotMode {
    #[default]
    Heal,
    Clone,
}

impl RawSpotMode {
    pub fn code(self) -> i32 {
        match self {
            RawSpotMode::Heal => 0,
            RawSpotMode::Clone => 1,
        }
    }

    pub fn from_code(code: i32) -> Self {
        if code == 1 {
            RawSpotMode::Clone
        } else {
            RawSpotMode::Heal
        }
    }
}

/// Crop/straighten geometry. `x/y/width/height` are normalized 0..1 and
/// `angle_deg` is the clockwise straighten angle.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct RawCrop {
    pub x: f64,
    pub y: f64,
    pub width: f64,
    pub height: f64,
    pub angle_deg: f64,
}

/// One circular spot heal/clone.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct RawSpot {
    pub x: f64,
    pub y: f64,
    pub radius: f64,
    pub mode: RawSpotMode,
}

/// One red-eye region: normalized box and the two 0..100 strengths.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct RawRedEye {
    pub x: f64,
    pub y: f64,
    pub width: f64,
    pub height: f64,
    pub pupil: f64,
    pub darken: f64,
}

/// Local adjustment kind.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum RawLocalKind {
    #[default]
    Brush,
    Graduated,
    Radial,
}

impl RawLocalKind {
    pub fn code(self) -> i32 {
        match self {
            RawLocalKind::Brush => 0,
            RawLocalKind::Graduated => 1,
            RawLocalKind::Radial => 2,
        }
    }

    pub fn from_code(code: i32) -> Self {
        match code {
            1 => RawLocalKind::Graduated,
            2 => RawLocalKind::Radial,
            _ => RawLocalKind::Brush,
        }
    }
}

/// Local adjustment effect amounts (Camera Raw-style units).
#[derive(Debug, Clone, PartialEq, Default)]
pub struct RawLocalEffects {
    pub exposure: f64,
    pub contrast: f64,
    pub highlights: f64,
    pub shadows: f64,
    pub saturation: f64,
    pub temperature: f64,
    pub tint: f64,
    pub clarity: f64,
}

/// One brush stroke, graduated filter, or radial filter edit.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct RawLocalAdjustment {
    pub kind: RawLocalKind,
    /// Normalized strokes/endpoints: brush path points, gradient start/end, or
    /// radial centre followed by a point on the ellipse edge.
    pub points: Vec<[f64; 2]>,
    pub radius: f64,
    pub feather: f64,
    pub effects: RawLocalEffects,
}

/// All non-destructive tools edited in the Camera Raw dialog.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct RawTools {
    /// Quarter turns clockwise (0..3).
    pub rotation: Option<i32>,
    pub crop: Option<RawCrop>,
    pub spots: Vec<RawSpot>,
    pub red_eyes: Vec<RawRedEye>,
    pub locals: Vec<RawLocalAdjustment>,
}

impl RawTools {
    pub fn is_empty(&self) -> bool {
        self.rotation.unwrap_or(0).rem_euclid(4) == 0
            && self.crop.is_none()
            && self.spots.is_empty()
            && self.red_eyes.is_empty()
            && self.locals.is_empty()
    }

    pub fn clear_geometry(&mut self) {
        self.rotation = None;
        self.crop = None;
    }

    pub fn has_geometry(&self) -> bool {
        self.rotation.unwrap_or(0).rem_euclid(4) != 0 || self.crop.is_some()
    }

    pub fn to_text(&self) -> String {
        let mut parts: Vec<String> = Vec::new();
        if let Some(rotation) = self.rotation {
            parts.push(format!("rot:{}", rotation.rem_euclid(4)));
        }
        if let Some(c) = &self.crop {
            parts.push(format!(
                "crop:{:.6},{:.6},{:.6},{:.6},{:.6}",
                c.x, c.y, c.width, c.height, c.angle_deg
            ));
        }
        for spot in &self.spots {
            parts.push(format!(
                "spot:{:.6},{:.6},{:.6},{}",
                spot.x,
                spot.y,
                spot.radius,
                spot.mode.code()
            ));
        }
        for eye in &self.red_eyes {
            parts.push(format!(
                "redeye:{:.6},{:.6},{:.6},{:.6},{:.3},{:.3}",
                eye.x, eye.y, eye.width, eye.height, eye.pupil, eye.darken
            ));
        }
        for local in &self.locals {
            let e = &local.effects;
            let mut value = format!(
                "local:{},{:.6},{:.6},{:.6},{:.6},{:.6},{:.6},{:.6},{:.6},{:.6},{:.6}",
                local.kind.code(),
                local.feather,
                local.radius,
                e.exposure,
                e.contrast,
                e.highlights,
                e.shadows,
                e.saturation,
                e.temperature,
                e.tint,
                e.clarity
            );
            for point in &local.points {
                value.push_str(&format!(",{:.6}:{:.6}", point[0], point[1]));
            }
            parts.push(value);
        }
        parts.sort();
        parts.join("|")
    }

    pub fn from_text(text: &str) -> Self {
        let mut tools = RawTools::default();
        for record in text.split('|') {
            let Some((key, value)) = record.split_once(':') else {
                continue;
            };
            match key.trim() {
                "rot" => {
                    if let Ok(n) = value.trim().parse::<i32>() {
                        tools.rotation = Some(n.rem_euclid(4));
                    }
                }
                "crop" => {
                    let nums: Vec<f64> = value.split(',').filter_map(parse_f64).collect();
                    if nums.len() >= 5 {
                        tools.crop = Some(RawCrop {
                            x: nums[0].clamp(0.0, 1.0),
                            y: nums[1].clamp(0.0, 1.0),
                            width: nums[2].clamp(0.01, 1.0),
                            height: nums[3].clamp(0.01, 1.0),
                            angle_deg: nums[4].clamp(-180.0, 180.0),
                        });
                    }
                }
                "spot" => {
                    let nums: Vec<f64> = value.split(',').filter_map(parse_f64).collect();
                    if nums.len() >= 4 {
                        tools.spots.push(RawSpot {
                            x: nums[0].clamp(0.0, 1.0),
                            y: nums[1].clamp(0.0, 1.0),
                            radius: nums[2].clamp(0.001, 0.5),
                            mode: RawSpotMode::from_code(nums[3] as i32),
                        });
                    }
                }
                "redeye" => {
                    let nums: Vec<f64> = value.split(',').filter_map(parse_f64).collect();
                    if nums.len() >= 6 {
                        tools.red_eyes.push(RawRedEye {
                            x: nums[0].clamp(0.0, 1.0),
                            y: nums[1].clamp(0.0, 1.0),
                            width: nums[2].clamp(0.001, 1.0),
                            height: nums[3].clamp(0.001, 1.0),
                            pupil: nums[4].clamp(0.0, 100.0),
                            darken: nums[5].clamp(0.0, 100.0),
                        });
                    }
                }
                "local" => {
                    let items: Vec<&str> = value.split(',').collect();
                    if items.len() >= 12 {
                        let Ok(kind) = items[0].parse::<i32>() else {
                            continue;
                        };
                        let nums: Vec<f64> =
                            items[1..11].iter().filter_map(|s| parse_f64(s)).collect();
                        if nums.len() < 10 {
                            continue;
                        }
                        let mut points = Vec::new();
                        for item in &items[11..] {
                            if let Some((x, y)) = item.split_once(':') {
                                if let (Some(x), Some(y)) = (parse_f64(x), parse_f64(y)) {
                                    points.push([x.clamp(0.0, 1.0), y.clamp(0.0, 1.0)]);
                                }
                            }
                        }
                        if !points.is_empty() {
                            tools.locals.push(RawLocalAdjustment {
                                kind: RawLocalKind::from_code(kind),
                                points,
                                feather: nums[0].clamp(0.0, 1.0),
                                radius: nums[1].clamp(0.001, 0.5),
                                effects: RawLocalEffects {
                                    exposure: nums[2].clamp(-5.0, 5.0),
                                    contrast: nums[3].clamp(-100.0, 100.0),
                                    highlights: nums[4].clamp(-100.0, 100.0),
                                    shadows: nums[5].clamp(-100.0, 100.0),
                                    saturation: nums[6].clamp(-100.0, 100.0),
                                    temperature: nums[7].clamp(-100.0, 100.0),
                                    tint: nums[8].clamp(-100.0, 100.0),
                                    clarity: nums[9].clamp(-100.0, 100.0),
                                },
                            });
                        }
                    }
                }
                _ => {}
            }
        }
        tools
    }
}

fn parse_f64(text: &str) -> Option<f64> {
    let value: f64 = text.trim().parse().ok()?;
    value.is_finite().then_some(value)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn tools_round_trip_through_text() {
        let tools = RawTools {
            rotation: Some(3),
            crop: Some(RawCrop {
                x: 0.1,
                y: 0.2,
                width: 0.7,
                height: 0.6,
                angle_deg: -2.5,
            }),
            spots: vec![RawSpot {
                x: 0.25,
                y: 0.75,
                radius: 0.03,
                mode: RawSpotMode::Clone,
            }],
            red_eyes: vec![RawRedEye {
                x: 0.4,
                y: 0.3,
                width: 0.05,
                height: 0.04,
                pupil: 50.0,
                darken: 60.0,
            }],
            locals: vec![RawLocalAdjustment {
                kind: RawLocalKind::Brush,
                points: vec![[0.2, 0.2], [0.3, 0.25]],
                radius: 0.08,
                feather: 0.5,
                effects: RawLocalEffects {
                    exposure: 0.4,
                    contrast: 12.0,
                    highlights: -15.0,
                    shadows: 20.0,
                    saturation: 10.0,
                    temperature: 5.0,
                    tint: -2.0,
                    clarity: 8.0,
                },
            }],
        };
        assert_eq!(RawTools::from_text(&tools.to_text()), tools);
        assert!(RawTools::default().is_empty());
        assert_eq!(RawTools::from_text("bogus|rot:2").rotation, Some(2));
    }
}
