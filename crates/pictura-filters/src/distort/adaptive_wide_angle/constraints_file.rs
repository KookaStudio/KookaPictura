//! Save/Load Constraints (#891): a Pictura text file, one constraint per
//! line, points as layer fractions so a set moves between layer sizes.
//! Adobe's constraint file is undocumented; no interop is claimed.
//!
//! ```text
//! # Pictura Adaptive Wide Angle constraints 1
//! line unfixed 0.1 0.2 0.8 0.25
//! line fixed 0.5236 0.1 0.6 0.9 0.6
//! polygon 0.1 0.1 0.9 0.1 0.9 0.9 0.1 0.9
//! ```

use super::{AwaConstraint, AwaOrientation};

const HEADER: &str = "# Pictura Adaptive Wide Angle constraints 1";

/// The file text for `constraints`.
pub fn awa_constraints_to_text(constraints: &[AwaConstraint]) -> String {
    let mut out = format!("{HEADER}\n");
    for c in constraints {
        let mut words = Vec::new();
        if c.polygon {
            words.push("polygon".to_string());
        } else {
            words.push("line".to_string());
            match c.orientation {
                AwaOrientation::Unfixed => words.push("unfixed".into()),
                AwaOrientation::Horizontal => words.push("horizontal".into()),
                AwaOrientation::Vertical => words.push("vertical".into()),
                AwaOrientation::Fixed(a) => {
                    words.push("fixed".into());
                    words.push(a.to_string());
                }
            }
        }
        words.extend(c.points.iter().flatten().map(f64::to_string));
        out.push_str(&words.join(" "));
        out.push('\n');
    }
    out
}

/// The constraints `text` holds, or `None` when the header is missing, a
/// line is malformed, or a point lies outside 0–1. Blank lines and further
/// `#` lines are skipped.
pub fn awa_constraints_from_text(text: &str) -> Option<Vec<AwaConstraint>> {
    let mut lines = text.lines().map(str::trim);
    if lines.next()? != HEADER {
        return None;
    }
    lines
        .filter(|l| !l.is_empty() && !l.starts_with('#'))
        .map(parse_line)
        .collect()
}

fn parse_line(line: &str) -> Option<AwaConstraint> {
    let mut words = line.split_whitespace();
    let polygon = match words.next()? {
        "polygon" => true,
        "line" => false,
        _ => return None,
    };
    let orientation = if polygon {
        AwaOrientation::Unfixed
    } else {
        match words.next()? {
            "unfixed" => AwaOrientation::Unfixed,
            "horizontal" => AwaOrientation::Horizontal,
            "vertical" => AwaOrientation::Vertical,
            "fixed" => AwaOrientation::Fixed(number(words.next()?)?),
            _ => return None,
        }
    };
    let coords = words.map(number).collect::<Option<Vec<f64>>>()?;
    if coords.iter().any(|v| !(0.0..=1.0).contains(v)) {
        return None;
    }
    let mut record = vec![f64::from(u8::from(polygon)), 0.0, 0.0];
    record.extend(coords);
    let mut constraint = AwaConstraint::from_record(&record)?;
    constraint.orientation = orientation;
    Some(constraint)
}

fn number(word: &str) -> Option<f64> {
    word.parse::<f64>().ok().filter(|v| v.is_finite())
}
