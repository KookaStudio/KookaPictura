//! Constraint editing past drawing (#891): rotation handles, Save/Load
//! Constraints, and the constraint lists a Smart Filter record stores.

use std::f64::consts::{FRAC_PI_4, PI};
use std::sync::Arc;

use cxx_qt_lib::QString;
use pictura_filters::{
    awa_constraints_from_text, awa_constraints_to_text, AwaConstraint, AwaOrientation,
};

use super::{awa_constraints, register, with_session};

/// The orientation a rotation handle drag to `angle` (radians, output
/// pixels, y down) leaves: fixed at that angle, or with `snap` (`S` held)
/// Horizontal or Vertical, whichever the angle is nearer.
pub(in crate::cxxqt_object) fn rotated_orientation(angle: f64, snap: bool) -> AwaOrientation {
    let a = angle.rem_euclid(PI);
    if snap {
        if a.min(PI - a) <= FRAC_PI_4 {
            AwaOrientation::Horizontal
        } else {
            AwaOrientation::Vertical
        }
    } else {
        // atan2's range, so a fixed angle reads as the solver measures it.
        AwaOrientation::Fixed((angle + PI).rem_euclid(2.0 * PI) - PI)
    }
}

pub(in crate::cxxqt_object::filter_tools::adaptive_wide_angle) fn awa_rotate(
    index: i32,
    angle: f64,
    snap: bool,
) -> bool {
    with_session(false, |s| {
        let Ok(i) = usize::try_from(index) else {
            return false;
        };
        if !s.params.constraints.get(i).is_some_and(|c| !c.polygon) || !angle.is_finite() {
            return false;
        }
        s.constraints()[i].orientation = rotated_orientation(angle, snap);
        s.resolve();
        true
    })
}

pub(in crate::cxxqt_object::filter_tools::adaptive_wide_angle) fn awa_constraints_text() -> QString
{
    with_session(QString::default(), |s| {
        QString::from(awa_constraints_to_text(&s.params.constraints).as_str())
    })
}

pub(in crate::cxxqt_object::filter_tools::adaptive_wide_angle) fn awa_load_constraints_text(
    text: &QString,
) -> bool {
    let Some(set) = awa_constraints_from_text(&text.to_string()) else {
        return false;
    };
    with_session(false, |s| {
        s.params.constraints = Arc::new(set);
        s.resolve();
        true
    })
}

/// Kept set `id`'s constraints as Smart Filter record lists; empty for id 0,
/// `None` for a set no longer kept.
pub(in crate::cxxqt_object) fn awa_constraint_records(id: u32) -> Option<Vec<Vec<f64>>> {
    Some(
        awa_constraints(id)?
            .iter()
            .map(AwaConstraint::to_record)
            .collect(),
    )
}

/// Keep a stored record's constraints for a re-edit and return the id the
/// slots name them by (0 for none); `None` when a list does not decode.
pub(in crate::cxxqt_object) fn awa_register_records(records: &[Vec<f64>]) -> Option<u32> {
    if records.is_empty() {
        return Some(0);
    }
    let set = records
        .iter()
        .map(|r| AwaConstraint::from_record(r))
        .collect::<Option<Vec<_>>>()?;
    Some(register(Arc::new(set)))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn rotation_fixes_and_snaps() {
        let deg = |d: f64| d.to_radians();
        match rotated_orientation(deg(30.0), false) {
            AwaOrientation::Fixed(a) => assert!((a - deg(30.0)).abs() < 1e-12),
            other => panic!("{other:?}"),
        }
        match rotated_orientation(deg(350.0), false) {
            AwaOrientation::Fixed(a) => assert!((a + deg(10.0)).abs() < 1e-12),
            other => panic!("{other:?}"),
        }
        assert_eq!(
            rotated_orientation(deg(30.0), true),
            AwaOrientation::Horizontal
        );
        assert_eq!(
            rotated_orientation(deg(60.0), true),
            AwaOrientation::Vertical
        );
        assert_eq!(
            rotated_orientation(deg(170.0), true),
            AwaOrientation::Horizontal
        );
        assert_eq!(
            rotated_orientation(deg(-95.0), true),
            AwaOrientation::Vertical
        );
    }

    #[test]
    fn records_register_for_a_re_edit() {
        let set = vec![AwaConstraint {
            points: vec![[0.1, 0.2], [0.9, 0.3]],
            polygon: false,
            orientation: AwaOrientation::Fixed(0.25),
        }];
        let records: Vec<Vec<f64>> = set.iter().map(AwaConstraint::to_record).collect();
        let id = awa_register_records(&records).expect("decodes");
        assert_eq!(awa_constraints(id).unwrap().as_slice(), set.as_slice());
        assert_eq!(awa_constraint_records(id), Some(records));
        assert_eq!(awa_register_records(&[]), Some(0));
        assert!(awa_register_records(&[vec![9.0]]).is_none());
    }
}
