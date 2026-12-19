//! Deterministic contact-sheet cell and thumbnail geometry.

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct SheetGrid {
    pub width: f64,
    pub height: f64,
    pub columns: u32,
    pub rows: u32,
    pub horizontal_gap: f64,
    pub vertical_gap: f64,
    pub caption_height: f64,
    pub down_first: bool,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct SheetRect {
    pub x: f64,
    pub y: f64,
    pub width: f64,
    pub height: f64,
}

impl SheetGrid {
    pub fn cell(self, index: u32) -> Option<SheetRect> {
        let count = self.columns.checked_mul(self.rows)?;
        if count == 0
            || index >= count
            || !self.width.is_finite()
            || !self.height.is_finite()
            || !self.horizontal_gap.is_finite()
            || !self.vertical_gap.is_finite()
            || !self.caption_height.is_finite()
            || self.width <= 0.0
            || self.height <= 0.0
            || self.horizontal_gap < 0.0
            || self.vertical_gap < 0.0
            || self.caption_height < 0.0
        {
            return None;
        }
        let width = (self.width - f64::from(self.columns - 1) * self.horizontal_gap)
            / f64::from(self.columns);
        let height =
            (self.height - f64::from(self.rows - 1) * self.vertical_gap) / f64::from(self.rows);
        if width <= 0.0 || height <= self.caption_height {
            return None;
        }
        let (column, row) = if self.down_first {
            (index / self.rows, index % self.rows)
        } else {
            (index % self.columns, index / self.columns)
        };
        Some(SheetRect {
            x: f64::from(column) * (width + self.horizontal_gap),
            y: f64::from(row) * (height + self.vertical_gap),
            width,
            height,
        })
    }

    pub fn thumbnail(
        self,
        index: u32,
        image_width: u32,
        image_height: u32,
        rotate: bool,
    ) -> Option<(SheetRect, bool)> {
        let cell = self.cell(index)?;
        if image_width == 0 || image_height == 0 {
            return None;
        }
        let available_height = cell.height - self.caption_height;
        let fit = |w: f64, h: f64| {
            let scale = (cell.width / w).min(available_height / h);
            (w * scale, h * scale)
        };
        let w = f64::from(image_width);
        let h = f64::from(image_height);
        let normal = fit(w, h);
        let turned = fit(h, w);
        let rotated = rotate && turned.0 * turned.1 > normal.0 * normal.1;
        let (width, height) = if rotated { turned } else { normal };
        Some((
            SheetRect {
                x: cell.x + (cell.width - width) / 2.0,
                y: cell.y + (available_height - height) / 2.0,
                width,
                height,
            },
            rotated,
        ))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn grid() -> SheetGrid {
        SheetGrid {
            width: 210.0,
            height: 110.0,
            columns: 2,
            rows: 2,
            horizontal_gap: 10.0,
            vertical_gap: 10.0,
            caption_height: 0.0,
            down_first: false,
        }
    }

    #[test]
    fn grid_order_and_spacing() {
        let across = grid();
        assert_eq!(across.cell(1).unwrap().x, 110.0);
        assert_eq!(across.cell(1).unwrap().y, 0.0);
        let down = SheetGrid {
            down_first: true,
            ..across
        };
        assert_eq!(down.cell(1).unwrap().x, 0.0);
        assert_eq!(down.cell(1).unwrap().y, 60.0);
        let auto = SheetGrid {
            horizontal_gap: 0.0,
            vertical_gap: 0.0,
            ..across
        };
        assert_eq!(auto.cell(1).unwrap().x, 105.0);
        assert!(SheetGrid {
            horizontal_gap: 210.0,
            ..across
        }
        .cell(0)
        .is_none());
        assert!(SheetGrid {
            width: f64::NAN,
            ..across
        }
        .cell(0)
        .is_none());
    }

    #[test]
    fn best_fit_rotation() {
        let sheet = SheetGrid {
            columns: 1,
            rows: 1,
            width: 100.0,
            height: 50.0,
            horizontal_gap: 0.0,
            vertical_gap: 0.0,
            ..grid()
        };
        let (rect, rotated) = sheet.thumbnail(0, 50, 100, true).unwrap();
        assert!(rotated);
        assert_eq!((rect.width, rect.height), (100.0, 50.0));
        assert!(!sheet.thumbnail(0, 100, 100, true).unwrap().1);
        assert!(!sheet.thumbnail(0, 50, 100, false).unwrap().1);
        assert!(sheet.thumbnail(0, 0, 100, true).is_none());
    }
}
