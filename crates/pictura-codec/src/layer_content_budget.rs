use std::mem::size_of;

use crate::budget::DecodeBudget;
use crate::common::Reader;
use crate::{DescValue, PsdError};

pub(crate) enum ContentError {
    Malformed,
    Resource(PsdError),
}

impl From<PsdError> for ContentError {
    fn from(error: PsdError) -> Self {
        Self::Resource(error)
    }
}

pub(crate) type ContentResult<T> = Result<T, ContentError>;

// Optional fields may ignore malformed data, but must propagate allocation failures.
pub(crate) fn optional<T>(result: ContentResult<T>) -> Result<Option<T>, PsdError> {
    match result {
        Ok(value) => Ok(Some(value)),
        Err(ContentError::Malformed) => Ok(None),
        Err(ContentError::Resource(error)) => Err(error),
    }
}

pub(crate) fn push<T>(
    values: &mut Vec<T>,
    value: T,
    budget: &mut DecodeBudget,
    what: &str,
) -> Result<(), PsdError> {
    if values.len() == values.capacity() {
        let capacity = values.capacity().checked_mul(2).ok_or_else(|| {
            PsdError::Unsupported(format!("{what} exceeds decode budget address space"))
        })?;
        let mut replacement = vec_with_capacity(capacity.max(4), budget, what)?;
        replacement.append(values);
        *values = replacement;
    }
    values.push(value);
    Ok(())
}

pub(crate) fn vec_with_capacity<T>(
    count: usize,
    budget: &mut DecodeBudget,
    what: &str,
) -> Result<Vec<T>, PsdError> {
    budget.charge(what, &[count, size_of::<T>()])?;
    let mut values = Vec::new();
    values.try_reserve_exact(count).map_err(|_| {
        PsdError::Unsupported(format!(
            "{what} allocation refused after decode budget admission"
        ))
    })?;
    Ok(values)
}

#[cfg(test)]
pub(crate) fn copy_payload(bytes: &[u8], budget: &mut DecodeBudget) -> Result<Vec<u8>, PsdError> {
    let mut copy = vec_with_capacity(bytes.len(), budget, "content payload copy")?;
    copy.extend_from_slice(bytes);
    Ok(copy)
}

pub(crate) fn copy_string(
    value: &str,
    budget: &mut DecodeBudget,
    what: &str,
) -> Result<String, PsdError> {
    budget.charge(what, &[value.len()])?;
    let mut copy = String::new();
    copy.try_reserve_exact(value.len()).map_err(|_| {
        PsdError::Unsupported(format!(
            "{what} allocation refused after decode budget admission"
        ))
    })?;
    copy.push_str(value);
    Ok(copy)
}

pub(crate) fn read_descriptor(
    bytes: &[u8],
    budget: &mut DecodeBudget,
) -> Result<Option<DescValue>, PsdError> {
    crate::descriptor::read_descriptor_with_budget(&mut Reader::new(bytes), budget)
}

type CubePoints = (usize, Vec<[f32; 3]>);

pub(crate) fn parse_cube(
    bytes: &[u8],
    budget: &mut DecodeBudget,
) -> Result<Option<CubePoints>, PsdError> {
    let Some((size, count)) = walk_cube(bytes, |_| {}) else {
        return Ok(None);
    };
    let mut points = vec_with_capacity(count, budget, "content LUT points")?;
    if walk_cube(bytes, |point| points.push(point)).is_none() {
        return Ok(None);
    }
    Ok(Some((size, points)))
}

fn walk_cube(bytes: &[u8], mut point: impl FnMut([f32; 3])) -> Option<(usize, usize)> {
    let text = std::str::from_utf8(bytes).ok()?;
    let mut size: Option<usize> = None;
    let mut count = 0usize;
    for raw in text.lines() {
        let line = raw.trim();
        if line.is_empty() || line.starts_with('#') || line.starts_with("TITLE") {
            continue;
        }
        if let Some(rest) = line.strip_prefix("LUT_3D_SIZE") {
            let n = rest.trim().parse().ok()?;
            if !(2..=64).contains(&n) {
                return None;
            }
            size = Some(n);
            continue;
        }
        if line.starts_with("DOMAIN_MIN") || line.starts_with("DOMAIN_MAX") {
            continue;
        }
        size?;
        if count == 64 * 64 * 64 {
            return None;
        }
        let mut parts = line.split_whitespace();
        let mut rgb = [0.0f32; 3];
        for component in &mut rgb {
            *component = parts.next()?.parse().ok()?;
            if !component.is_finite() {
                return None;
            }
        }
        if parts.next().is_some() {
            return None;
        }
        count += 1;
        point(rgb);
    }
    let size = size?;
    (count == size * size * size).then_some((size, count))
}

#[cfg(test)]
mod tests;
