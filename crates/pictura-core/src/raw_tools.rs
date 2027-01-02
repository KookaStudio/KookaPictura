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
#[derive(Debug, Clone, PartialEq)]
pub struct RawSpot {
    pub x: f64,
    pub y: f64,
    pub radius: f64,
    pub mode: RawSpotMode,
    pub path: Vec<[f64; 2]>,
    pub source_x: f64,
    pub source_y: f64,
    pub opacity: f64,
    pub feather: f64,
}

impl Default for RawSpot {
    fn default() -> Self {
        Self {
            x: Default::default(),
            y: Default::default(),
            radius: 0.05,
            mode: Default::default(),
            path: Default::default(),
            source_x: -1.0,
            source_y: -1.0,
            opacity: 100.0,
            feather: 0.35,
        }
    }
}

/// One red-eye region: normalized box and the two 0..100 strengths.
#[derive(Debug, Clone, PartialEq)]
pub struct RawRedEye {
    pub x: f64,
    pub y: f64,
    pub width: f64,
    pub height: f64,
    pub pupil: f64,
    pub darken: f64,

    pub pet: bool,
    pub catchlight: bool,
    pub light_x: f64,
    pub light_y: f64,
}

impl Default for RawRedEye {
    fn default() -> Self {
        Self {
            x: Default::default(),
            y: Default::default(),
            width: Default::default(),
            height: Default::default(),
            pupil: Default::default(),
            darken: Default::default(),
            pet: false,
            catchlight: false,
            light_x: 0.35,
            light_y: 0.35,
        }
    }
}

#[derive(Debug, Clone, PartialEq)]
pub struct RawStroke {
    pub points: Vec<[f64; 2]>,

    pub erase: bool,
    pub radius: f64,
    pub feather: f64,
    pub flow: f64,
    pub density: f64,
    pub auto_mask: bool,
}

impl Default for RawStroke {
    fn default() -> Self {
        Self {
            points: Default::default(),
            erase: false,
            radius: 0.05,
            feather: 0.5,
            flow: 100.0,
            density: 100.0,
            auto_mask: false,
        }
    }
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
#[derive(Debug, Clone, PartialEq)]
pub struct RawLocalAdjustment {
    pub kind: RawLocalKind,
    /// Normalized strokes/endpoints: brush path points, gradient start/end, or
    /// radial centre followed by a point on the ellipse edge.
    pub points: Vec<[f64; 2]>,
    pub radius: f64,
    pub feather: f64,
    pub effects: RawLocalEffects,
    pub strokes: Vec<RawStroke>,
    pub flow: f64,
    pub density: f64,
    pub auto_mask: bool,
    pub angle: f64,
    pub invert: bool,
    pub range: f64,
    pub low: f64,
    pub high: f64,
    pub color: f64,
    pub tolerance: f64,
    pub whites: f64,
    pub blacks: f64,
    pub texture: f64,
    pub dehaze: f64,
    pub sharpness: f64,
    pub noise: f64,
    pub moire: f64,
    pub defringe: f64,
    pub wash: f64,
    pub amount: f64,
}

impl Default for RawLocalAdjustment {
    fn default() -> Self {
        Self {
            kind: Default::default(),
            points: Default::default(),
            radius: 0.05,
            feather: 0.5,
            effects: Default::default(),
            strokes: Default::default(),
            flow: 100.0,
            density: 100.0,
            auto_mask: false,
            angle: 0.0,
            invert: false,
            range: 0.0,
            low: 0.0,
            high: 100.0,
            color: 0.0,
            tolerance: 30.0,
            whites: 0.0,
            blacks: 0.0,
            texture: 0.0,
            dehaze: 0.0,
            sharpness: 0.0,
            noise: 0.0,
            moire: 0.0,
            defringe: 0.0,
            wash: 0.0,
            amount: 0.0,
        }
    }
}

/// All non-destructive tools edited in the Camera Raw dialog.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct RawTools {
    pub flip_x: bool,
    pub flip_y: bool,
    /// Quarter turns clockwise (0..3).
    pub rotation: Option<i32>,
    pub crop: Option<RawCrop>,
    pub spots: Vec<RawSpot>,
    pub red_eyes: Vec<RawRedEye>,
    pub locals: Vec<RawLocalAdjustment>,
}

impl RawTools {
    pub fn is_empty(&self) -> bool {
        !self.flip_x
            && !self.flip_y
            && self.rotation.unwrap_or(0).rem_euclid(4) == 0
            && self.crop.is_none()
            && self.spots.is_empty()
            && self.red_eyes.is_empty()
            && self.locals.is_empty()
    }

    pub fn clear_geometry(&mut self) {
        self.flip_x = false;
        self.flip_y = false;
        self.rotation = None;
        self.crop = None;
    }

    pub fn has_geometry(&self) -> bool {
        self.flip_x
            || self.flip_y
            || self.rotation.unwrap_or(0).rem_euclid(4) != 0
            || self.crop.is_some()
    }

    pub fn to_text(&self) -> String {
        let mut parts: Vec<String> = Vec::new();
        if self.flip_x {
            parts.push("flip:x".into());
        }
        if self.flip_y {
            parts.push("flip:y".into());
        }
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
            let mut value = format!(
                "spot:{:.6},{:.6},{:.6},{}",
                spot.x,
                spot.y,
                spot.radius,
                spot.mode.code()
            );
            append_options(
                &mut value,
                &[spot.source_x, spot.source_y, spot.opacity, spot.feather],
            );
            for point in &spot.path {
                value.push_str(&format!(",{:.6}:{:.6}", point[0], point[1]));
            }
            parts.push(value);
        }
        for eye in &self.red_eyes {
            let mut value = format!(
                "redeye:{:.6},{:.6},{:.6},{:.6},{:.3},{:.3}",
                eye.x, eye.y, eye.width, eye.height, eye.pupil, eye.darken
            );
            append_options(
                &mut value,
                &[
                    u8::from(eye.pet) as f64,
                    u8::from(eye.catchlight) as f64,
                    eye.light_x,
                    eye.light_y,
                ],
            );

            parts.push(value);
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
            append_options(
                &mut value,
                &[
                    local.flow,
                    local.density,
                    u8::from(local.auto_mask) as f64,
                    local.angle,
                    u8::from(local.invert) as f64,
                    local.range,
                    local.low,
                    local.high,
                    local.color,
                    local.tolerance,
                    local.whites,
                    local.blacks,
                    local.texture,
                    local.dehaze,
                    local.sharpness,
                    local.noise,
                    local.moire,
                    local.defringe,
                    local.wash,
                    local.amount,
                ],
            );
            for stroke in &local.strokes {
                append_options(
                    &mut value,
                    &[
                        u8::from(stroke.erase) as f64,
                        stroke.radius,
                        stroke.feather,
                        stroke.flow,
                        stroke.density,
                        u8::from(stroke.auto_mask) as f64,
                    ],
                );
                for point in &stroke.points {
                    value.push_str(&format!(",{:.6}:{:.6}", point[0], point[1]));
                }
            }
            parts.push(value);
        }
        // Preserve the application order of overlapping corrections.
        parts.join("|")
    }

    pub fn from_text(text: &str) -> Self {
        let mut tools = RawTools::default();
        for record in text.split('|') {
            let Some((key, value)) = record.split_once(':') else {
                continue;
            };
            let mut extensions = value.split('~');
            let value = extensions.next().unwrap_or_default();
            let extension = extensions.next().unwrap_or_default();
            match key.trim() {
                "flip" if value == "x" => tools.flip_x = true,
                "flip" if value == "y" => tools.flip_y = true,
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
                        let options = values(extension, &[-1.0, -1.0, 100.0, 0.35]);
                        tools.spots.push(RawSpot {
                            source_x: options[0].clamp(-1.0, 1.0),
                            source_y: options[1].clamp(-1.0, 1.0),
                            opacity: options[2].clamp(0.0, 100.0),
                            feather: options[3].clamp(0.0, 1.0),
                            path: points_of(extension),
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
                        let options = values(extension, &[0.0, 0.0, 0.35, 0.35]);
                        tools.red_eyes.push(RawRedEye {
                            pet: options[0] != 0.0,
                            catchlight: options[1] != 0.0,
                            light_x: options[2].clamp(0.0, 1.0),
                            light_y: options[3].clamp(0.0, 1.0),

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
                            let options = values(
                                extension,
                                &[
                                    100.0, 100.0, 0.0, 0.0, 0.0, 0.0, 0.0, 100.0, 0.0, 30.0, 0.0,
                                    0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0,
                                ],
                            );
                            tools.locals.push(RawLocalAdjustment {
                                flow: options[0].clamp(0.0, 100.0),
                                density: options[1].clamp(0.0, 100.0),
                                auto_mask: options[2] != 0.0,
                                angle: options[3].clamp(-180.0, 180.0),
                                invert: options[4] != 0.0,
                                range: options[5].clamp(0.0, 3.0),
                                low: options[6].clamp(0.0, 100.0),
                                high: options[7].clamp(0.0, 100.0),
                                color: options[8].clamp(0.0, 16777215.0),
                                tolerance: options[9].clamp(0.0, 100.0),
                                whites: options[10].clamp(-100.0, 100.0),
                                blacks: options[11].clamp(-100.0, 100.0),
                                texture: options[12].clamp(-100.0, 100.0),
                                dehaze: options[13].clamp(-100.0, 100.0),
                                sharpness: options[14].clamp(-100.0, 100.0),
                                noise: options[15].clamp(-100.0, 100.0),
                                moire: options[16].clamp(-100.0, 100.0),
                                defringe: options[17].clamp(-100.0, 100.0),
                                wash: options[18].clamp(0.0, 16777215.0),
                                amount: options[19].clamp(0.0, 100.0),
                                strokes: extensions
                                    .map(|text| {
                                        let options =
                                            values(text, &[0.0, 0.05, 0.5, 100.0, 100.0, 0.0]);
                                        RawStroke {
                                            points: points_of(text),
                                            erase: options[0] != 0.0,
                                            radius: options[1].clamp(0.001, 0.5),
                                            feather: options[2].clamp(0.0, 1.0),
                                            flow: options[3].clamp(0.0, 100.0),
                                            density: options[4].clamp(0.0, 100.0),
                                            auto_mask: options[5] != 0.0,
                                        }
                                    })
                                    .filter(|s| !s.points.is_empty())
                                    .collect(),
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

fn append_options(text: &mut String, options: &[f64]) {
    text.push('~');
    text.push_str(
        &options
            .iter()
            .map(|value| format!("{value:.6}"))
            .collect::<Vec<_>>()
            .join(","),
    );
}

fn values<const N: usize>(text: &str, defaults: &[f64; N]) -> [f64; N] {
    let mut result = *defaults;
    for (field, slot) in text.split(',').zip(&mut result) {
        if let Some(value) = parse_f64(field) {
            *slot = value;
        }
    }
    result
}

fn points_of(text: &str) -> Vec<[f64; 2]> {
    text.split(',')
        .filter_map(|pair| {
            let (x, y) = pair.split_once(':')?;
            Some([parse_f64(x)?.clamp(0.0, 1.0), parse_f64(y)?.clamp(0.0, 1.0)])
        })
        .collect()
}

fn parse_f64(text: &str) -> Option<f64> {
    let value: f64 = text.trim().parse().ok()?;
    value.is_finite().then_some(value)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn raw_tool_extensions() {
        let local = RawLocalAdjustment {
            points: vec![[0.1, 0.2]],
            invert: true,
            texture: 45.0,
            strokes: vec![RawStroke {
                erase: true,
                points: vec![[0.4, 0.5]],
                ..Default::default()
            }],
            ..Default::default()
        };
        let tools = RawTools {
            locals: vec![local],
            flip_x: true,
            ..Default::default()
        };
        assert_eq!(RawTools::from_text(&tools.to_text()), tools);
        let old = "local:1,0.5,0.1,1,0,0,0,0,0,0,0,0:0,1:1";
        assert_eq!(RawTools::from_text(old).locals[0].points[0], [0.0, 0.0]);
    }

    #[test]
    fn tools_round_trip_through_text() {
        let tools = RawTools {
            flip_x: false,
            flip_y: false,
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
                ..Default::default()
            }],
            red_eyes: vec![RawRedEye {
                x: 0.4,
                y: 0.3,
                width: 0.05,
                height: 0.04,
                pupil: 50.0,
                darken: 60.0,
                ..Default::default()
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
                ..Default::default()
            }],
        };
        assert_eq!(RawTools::from_text(&tools.to_text()), tools);
        assert!(RawTools::default().is_empty());
        assert_eq!(RawTools::from_text("bogus|rot:2").rotation, Some(2));
    }
}
