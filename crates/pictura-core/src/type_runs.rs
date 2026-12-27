//! Character runs: consecutive stretches of one type layer's text, each with
//! its own character attributes.

use crate::CharacterAttrs;

/// `len` UTF-16 units of text set in `character`. EngineData, `QString` and the
/// caret all count UTF-16 units.
#[derive(Debug, Clone, PartialEq)]
pub struct CharacterRun {
    pub len: usize,
    /// The face's PostScript name when a file named one.
    pub font: Option<String>,
    pub character: CharacterAttrs,
}

/// `runs` fitted to `text`: the last run is clipped or extended to its end,
/// empty runs are dropped and equal neighbours merged. Empty when one style
/// covers everything, which the layer's own `character` then holds.
pub fn normalize_runs(runs: Vec<CharacterRun>, text: &str) -> Vec<CharacterRun> {
    let total = text.encode_utf16().count();
    let mut left = total;
    let mut out: Vec<CharacterRun> = Vec::new();
    for mut run in runs {
        run.len = run.len.min(left);
        left -= run.len;
        if run.len == 0 {
            continue;
        }
        match out.last_mut() {
            Some(last) if last.character == run.character => last.len += run.len,
            _ => out.push(run),
        }
    }
    if let Some(last) = out.last_mut() {
        last.len += left;
    }
    if out.len() < 2 {
        out.clear();
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    fn run(len: usize, size: f64) -> CharacterRun {
        CharacterRun {
            len,
            font: None,
            character: CharacterAttrs {
                size,
                ..CharacterAttrs::default()
            },
        }
    }

    fn shape(runs: &[CharacterRun]) -> Vec<(usize, f64)> {
        runs.iter().map(|r| (r.len, r.character.size)).collect()
    }

    #[test]
    fn runs_are_fitted_merged_and_dropped() {
        let fit = |runs, text| shape(&normalize_runs(runs, text));
        assert_eq!(
            fit(
                vec![run(2, 10.0), run(0, 5.0), run(1, 10.0), run(9, 20.0)],
                "abcde"
            ),
            [(3, 10.0), (2, 20.0)]
        );
        assert_eq!(
            fit(vec![run(1, 10.0), run(1, 20.0)], "a\u{1f600}b"),
            [(1, 10.0), (3, 20.0)],
            "an emoji is two units"
        );
        assert!(fit(vec![run(1, 10.0), run(4, 10.0)], "abcde").is_empty());
        assert!(fit(vec![run(5, 10.0), run(4, 20.0)], "abcde").is_empty());
        assert!(fit(Vec::new(), "abcde").is_empty());
    }
}
