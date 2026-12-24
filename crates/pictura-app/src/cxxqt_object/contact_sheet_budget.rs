//! Practical bounds for a contact-sheet job, held through publication.

use pictura_render::SheetGrid;

pub(super) const MAX_FILES: usize = 100;
pub(super) const MAX_PAGES: u64 = 16;
pub(super) const MAX_CELLS: u64 = 50;
pub(super) const MAX_PAGE_PIXELS: u64 = 4_000_000;
const MAX_FILE_BYTES: u64 = super::helpers::automate_raster::MAX_FILE_BYTES;
const LAYER_BYTES: u64 = 2 * 1024 * 1024;

/// The reservation covers retained pages and one source's decode workspace.
/// Codec limits are practical ceilings, not a proof of Qt's allocations.
pub(super) fn estimate(count: usize, grid: SheetGrid, captions: bool) -> Result<u64, &'static str> {
    if count == 0 || count > MAX_FILES {
        return Err("Contact sheets accept 1 to 100 images.");
    }
    let cells = u64::from(grid.columns)
        .checked_mul(u64::from(grid.rows))
        .filter(|&n| n > 0 && n <= MAX_CELLS)
        .ok_or("The contact-sheet grid exceeds 50 cells.")?;
    if grid.cell(0).is_none()
        || !grid.width.is_finite()
        || !grid.height.is_finite()
        || grid.width.fract() != 0.0
        || grid.height.fract() != 0.0
        || grid.width < 1.0
        || grid.height < 1.0
        || grid.width > f64::from(u32::MAX)
        || grid.height > f64::from(u32::MAX)
    {
        return Err("Invalid contact-sheet geometry.");
    }
    let pixels = (grid.width as u64)
        .checked_mul(grid.height as u64)
        .filter(|&n| n <= MAX_PAGE_PIXELS)
        .ok_or("A contact-sheet page exceeds 4 million pixels.")?;
    let count = u64::try_from(count).map_err(|_| "Too many contact-sheet sources.")?;
    let pages = count
        .checked_add(cells - 1)
        .ok_or("Contact-sheet estimate overflow.")?
        / cells;
    if pages > MAX_PAGES {
        return Err("Contact sheets are limited to 16 pages.");
    }
    let layers = count
        .checked_mul(if captions { 2 } else { 1 })
        .and_then(|n| n.checked_add(pages))
        .ok_or("Contact-sheet estimate overflow.")?;
    let page_bytes = pixels
        .checked_mul(64)
        .and_then(|n| n.checked_mul(pages))
        .ok_or("Contact-sheet estimate overflow.")?;
    let layer_bytes = layers
        .checked_mul(LAYER_BYTES)
        .ok_or("Contact-sheet estimate overflow.")?;
    MAX_FILE_BYTES
        .checked_add(page_bytes)
        .and_then(|n| n.checked_add(layer_bytes))
        .ok_or("Contact-sheet estimate overflow.")
}

#[cfg(test)]
mod tests {
    use super::*;

    fn grid() -> SheetGrid {
        SheetGrid {
            width: 100.0,
            height: 100.0,
            columns: 2,
            rows: 2,
            horizontal_gap: 0.0,
            vertical_gap: 0.0,
            caption_height: 0.0,
            down_first: false,
        }
    }

    #[test]
    fn contact_sheet_limits_and_reservation() {
        assert!(estimate(1, grid(), false).is_ok());
        assert!(estimate(0, grid(), false).is_err());
        assert!(estimate(101, grid(), false).is_err());
        assert!(estimate(65, grid(), false).is_err());
        assert!(estimate(
            1,
            SheetGrid {
                columns: 51,
                rows: 1,
                ..grid()
            },
            false
        )
        .is_err());
        assert!(estimate(
            1,
            SheetGrid {
                width: 4001.0,
                height: 1000.0,
                ..grid()
            },
            false
        )
        .is_err());
        assert!(estimate(
            1,
            SheetGrid {
                width: f64::INFINITY,
                ..grid()
            },
            false
        )
        .is_err());
        assert!(super::super::helpers::automate_raster::probe(&[], "psd").is_err());
        assert!(super::super::helpers::automate_raster::probe(&[], "png").is_err());
    }
}
