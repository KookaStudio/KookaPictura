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
    merge_runs(clip_runs(runs, text))
}

/// `runs` with the last one clipped or extended to the end of `text`, and
/// empty runs dropped.
pub fn clip_runs(mut runs: Vec<CharacterRun>, text: &str) -> Vec<CharacterRun> {
    let mut left = text.encode_utf16().count();
    runs.retain_mut(|run| {
        run.len = run.len.min(left);
        left -= run.len;
        run.len > 0
    });
    if let Some(last) = runs.last_mut() {
        last.len += left;
    }
    runs
}

/// `runs` with equal neighbours merged; empty when one style is left.
pub fn merge_runs(runs: Vec<CharacterRun>) -> Vec<CharacterRun> {
    let mut out: Vec<CharacterRun> = Vec::new();
    for run in runs {
        match out.last_mut() {
            Some(last) if last.character == run.character => last.len += run.len,
            _ => out.push(run),
        }
    }
    if out.len() < 2 {
        out.clear();
    }
    out
}

/// Follow a text edit: `removed` units at `at` became `inserted` ones, which
/// take the style of the first removed character, or with none removed the
/// style before them. May leave empty runs.
pub fn splice_runs(runs: &mut [CharacterRun], at: usize, removed: usize, inserted: usize) {
    let owner = if removed > 0 {
        at
    } else {
        at.saturating_sub(1)
    };
    let mut start = 0;
    for run in runs {
        let end = start + run.len;
        run.len -= end.min(at + removed).saturating_sub(start.max(at));
        if (start..end).contains(&owner) {
            run.len += inserted;
        }
        start = end;
    }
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

    #[test]
    fn runs_follow_a_splice() {
        let splice = |at, removed, inserted| {
            let mut runs = vec![run(2, 10.0), run(3, 20.0), run(2, 30.0)];
            splice_runs(&mut runs, at, removed, inserted);
            runs.iter().map(|r| r.len).collect::<Vec<_>>()
        };
        assert_eq!(splice(0, 2, 5), [5, 3, 2], "a whole run");
        assert_eq!(splice(3, 1, 4), [2, 6, 2], "inside a run");
        assert_eq!(splice(1, 5, 1), [2, 0, 1], "across runs");
        assert_eq!(
            splice(2, 0, 3),
            [5, 3, 2],
            "an insertion joins what it follows"
        );
        assert_eq!(splice(0, 0, 1), [3, 3, 2]);
        assert_eq!(splice(2, 3, 0), [2, 0, 2], "a deletion");
    }
}
