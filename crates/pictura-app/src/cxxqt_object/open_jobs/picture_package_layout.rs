use std::fmt::Write as _;
use std::io::Read as _;
use std::path::Path;

pub(super) const LETTER: &str = "pictura-picture-package 1\nname Two 4 × 6 prints\npage-mm 215.900 279.400\nslot-mm 15.000 20.000 152.400 101.600\nslot-mm 15.000 140.000 152.400 101.600\n";
pub(super) const A4: &str = "pictura-picture-package 1\nname Four 3 × 4 prints\npage-mm 210.000 297.000\nslot-mm 15.000 20.000 76.200 101.600\nslot-mm 110.000 20.000 76.200 101.600\nslot-mm 15.000 145.000 76.200 101.600\nslot-mm 110.000 145.000 76.200 101.600\n";
const HEADER: &str = "pictura-picture-package 1";
const MAX_LAYOUT_BYTES: usize = 16 * 1024;
const MAX_PAGE_PIXELS: u64 = 64_000_000;

#[derive(Clone, Debug, PartialEq, Eq)]
pub(super) struct Layout {
    pub name: String,
    width: u32,
    height: u32,
    slots: Vec<[u32; 4]>,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub(super) struct PixelSlot {
    pub x: u32,
    pub y: u32,
    pub width: u32,
    pub height: u32,
}

impl Layout {
    pub fn parse(bytes: &[u8]) -> Result<Self, &'static str> {
        if bytes.len() > MAX_LAYOUT_BYTES {
            return Err("The layout exceeds 16 KiB.");
        }
        let text = std::str::from_utf8(bytes).map_err(|_| "The layout is not UTF-8.")?;
        let mut lines = text.lines();
        if lines.next() != Some(HEADER) {
            return Err("Unrecognized Picture Package layout version.");
        }
        let name = lines
            .next()
            .and_then(|line| line.strip_prefix("name "))
            .ok_or("The layout name is missing.")?;
        if name.is_empty()
            || name.trim() != name
            || name.chars().count() > 80
            || name.chars().any(char::is_control)
        {
            return Err("Invalid layout name.");
        }
        let [width, height] = geometry(lines.next(), "page-mm ")?;
        if !(25_000..=650_000).contains(&width) || !(25_000..=650_000).contains(&height) {
            return Err("Each page side must be between 25 and 650 mm.");
        }
        let mut slots: Vec<[u32; 4]> = Vec::new();
        for line in lines {
            if slots.len() == 64 {
                return Err("A layout may contain at most 64 slots.");
            }
            let [x, y, w, h] = geometry(Some(line), "slot-mm ")?;
            let right = x.checked_add(w).filter(|right| *right <= width);
            let bottom = y.checked_add(h).filter(|bottom| *bottom <= height);
            let (Some(right), Some(bottom)) = (right, bottom) else {
                return Err("A slot extends beyond the page.");
            };
            if w == 0 || h == 0 {
                return Err("A slot must have positive width and height.");
            }
            if slots.iter().any(|&[left, top, sw, sh]| {
                x < left + sw && left < right && y < top + sh && top < bottom
            }) {
                return Err("Picture Package slots cannot overlap.");
            }
            slots.push([x, y, w, h]);
        }
        if slots.is_empty() {
            return Err("The layout needs at least one slot.");
        }
        Ok(Self {
            name: name.into(),
            width,
            height,
            slots,
        })
    }

    pub fn read(path: &Path) -> Result<Self, String> {
        let mut options = std::fs::OpenOptions::new();
        options.read(true);
        #[cfg(unix)]
        {
            use std::os::unix::fs::OpenOptionsExt as _;
            options.custom_flags(libc::O_NONBLOCK | libc::O_NOCTTY | libc::O_NOFOLLOW);
        }
        let file = options.open(path).map_err(|error| error.to_string())?;
        if !file
            .metadata()
            .map_err(|error| error.to_string())?
            .is_file()
        {
            return Err("The layout must be a regular file.".into());
        }
        let mut bytes = [0; MAX_LAYOUT_BYTES + 1];
        let mut remaining = bytes.as_mut_slice();
        let mut file = file;
        while !remaining.is_empty() {
            let count = file.read(remaining).map_err(|error| error.to_string())?;
            if count == 0 {
                break;
            }
            remaining = &mut remaining[count..];
        }
        let len = MAX_LAYOUT_BYTES + 1 - remaining.len();
        Self::parse(&bytes[..len]).map_err(str::to_owned)
    }

    pub fn physical(&self) -> (u32, u32, &[[u32; 4]]) {
        (self.width, self.height, &self.slots)
    }

    pub fn to_text(&self) -> Result<String, &'static str> {
        let mut out = format!("{HEADER}\nname {}\n", self.name);
        write_geometry(&mut out, "page-mm", &[self.width, self.height]);
        for slot in &self.slots {
            write_geometry(&mut out, "slot-mm", slot);
        }
        Self::parse(out.as_bytes())?;
        Ok(out)
    }

    pub fn pixels(&self, ppi: u32) -> Result<(u32, u32, Vec<PixelSlot>), &'static str> {
        if !(36..=600).contains(&ppi) {
            return Err("Resolution must be between 36 and 600 ppi.");
        }
        let px = |edge| ((u64::from(edge) * u64::from(ppi) + 12_700) / 25_400) as u32;
        let width = px(self.width);
        let height = px(self.height);
        if u64::from(width) * u64::from(height) > MAX_PAGE_PIXELS {
            return Err("A package page exceeds 64 million pixels.");
        }
        let slots = self
            .slots
            .iter()
            .map(|&[x, y, w, h]| {
                let (left, top) = (px(x), px(y));
                let (width, height) = (px(x + w) - left, px(y + h) - top);
                if width == 0 || height == 0 {
                    return Err("A slot is too small at the selected resolution.");
                }
                Ok(PixelSlot {
                    x: left,
                    y: top,
                    width,
                    height,
                })
            })
            .collect::<Result<Vec<_>, _>>()?;
        Ok((width, height, slots))
    }
}

fn geometry<const N: usize>(line: Option<&str>, prefix: &str) -> Result<[u32; N], &'static str> {
    let line = line
        .and_then(|value| value.strip_prefix(prefix))
        .ok_or("Missing layout geometry.")?;
    let mut fields = line.split(' ');
    let mut result = [0; N];
    for value in &mut result {
        *value = fields
            .next()
            .and_then(parse_mm)
            .ok_or("Invalid layout geometry.")?;
    }
    if fields.next().is_some() {
        return Err("Unexpected field in layout geometry.");
    }
    Ok(result)
}

fn parse_mm(input: &str) -> Option<u32> {
    let decimal = |text: &str| {
        if text.is_empty() || !text.bytes().all(|byte| byte.is_ascii_digit()) {
            return None;
        }
        text.parse::<u32>().ok()
    };
    let (whole, fraction) = match input.split_once('.') {
        Some((whole, fraction)) if fraction.len() <= 3 => (
            whole,
            decimal(fraction)? * 10u32.pow(3 - fraction.len() as u32),
        ),
        Some(_) => return None,
        None => (input, 0),
    };
    decimal(whole)?.checked_mul(1000)?.checked_add(fraction)
}

fn write_geometry(out: &mut String, prefix: &str, values: &[u32]) {
    out.push_str(prefix);
    for value in values {
        write!(out, " {}.{:03}", value / 1000, value % 1000).expect("String writes cannot fail");
    }
    out.push('\n');
}

#[cfg(test)]
mod tests;
