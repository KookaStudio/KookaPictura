//! Text edits that keep each character run on its own text.

use std::ops::Range;

use pictura_core::TypeSpec;

/// Replace the byte `range` of `spec`'s text; the runs follow.
fn splice_text(spec: &mut TypeSpec, range: Range<usize>, replacement: &str) {
    pictura_core::splice_runs(
        &mut spec.runs,
        units(&spec.text[..range.start]),
        units(&spec.text[range.clone()]),
        units(replacement),
    );
    spec.text.replace_range(range, replacement);
}

fn units(text: &str) -> usize {
    text.encode_utf16().count()
}

/// Replace the byte ranges `matches` (in text order) of `spec`'s text, each
/// replacement in the style of the characters it stands for.
pub(crate) fn replace_text_ranges(
    spec: &mut TypeSpec,
    matches: &[(usize, usize)],
    replacement: &str,
) {
    for &(start, end) in matches.iter().rev() {
        splice_text(spec, start..end, replacement);
    }
}

/// Set `spec`'s text to `text`. Words the two share keep their styles, and what
/// stands between them takes the style of the text it replaces.
pub(crate) fn change_text(spec: &mut TypeSpec, text: &str) {
    for (old, new) in changes(&spec.text, text).into_iter().rev() {
        let (mut old, mut new) = narrow(&spec.text, text, old, new, char::is_whitespace);
        // A value in one style is replaced whole: `5` to `15` inserts nothing
        // in the style before it. Several styles keep the characters they share.
        if spans_runs(spec, &old) {
            (old, new) = narrow(&spec.text, text, old, new, |_| true);
        }
        splice_text(spec, old, &text[new]);
    }
}

fn spans_runs(spec: &TypeSpec, range: &Range<usize>) -> bool {
    let start = units(&spec.text[..range.start]);
    let end = start + units(&spec.text[range.clone()]);
    let mut at = 0;
    spec.runs.iter().any(|run| {
        at += run.len;
        start < at && at < end
    })
}

/// `old` of `a` and `new` of `b` without the characters both start or end with,
/// as far as `trims` allows.
fn narrow(
    a: &str,
    b: &str,
    old: Range<usize>,
    new: Range<usize>,
    trims: fn(char) -> bool,
) -> (Range<usize>, Range<usize>) {
    let shared = |pairs: &mut dyn Iterator<Item = (char, char)>| -> usize {
        pairs
            .take_while(|(x, y)| x == y && trims(*x))
            .map(|(x, _)| x.len_utf8())
            .sum()
    };
    let head = shared(&mut a[old.clone()].chars().zip(b[new.clone()].chars()));
    let (old, new) = (old.start + head..old.end, new.start + head..new.end);
    let (x, y) = (a[old.clone()].chars().rev(), b[new.clone()].chars().rev());
    let tail = shared(&mut x.zip(y));
    (old.start..old.end - tail, new.start..new.end - tail)
}

fn is_word_char(ch: char) -> bool {
    ch.is_alphanumeric() || ch == '_'
}

/// The byte ranges of `text`'s words and of each other visible character.
fn words(text: &str) -> Vec<Range<usize>> {
    let mut out: Vec<Range<usize>> = Vec::new();
    let mut inside = false;
    for (at, ch) in text.char_indices() {
        let end = at + ch.len_utf8();
        let word = is_word_char(ch);
        match out.last_mut() {
            Some(last) if word && inside => last.end = end,
            _ if !ch.is_whitespace() => out.push(at..end),
            _ => {}
        }
        inside = word;
    }
    out
}

/// What stands between the words of the longest common subsequence of `a` and
/// `b`, as byte ranges of each, in text order. As many words on both sides
/// replace each other one by one.
///
/// ponytail: past `MOST` word pairs the whole text counts as one change.
fn changes(a: &str, b: &str) -> Vec<(Range<usize>, Range<usize>)> {
    const MOST: usize = 4_000_000;
    let (old, new) = (words(a), words(b));
    let mut out = Vec::new();
    let mut between = |old: Range<usize>, new: Range<usize>| {
        let named = |text: &str, range: &Range<usize>| -> Vec<Range<usize>> {
            let words = words(&text[range.clone()]).into_iter();
            words
                .map(|w| range.start + w.start..range.start + w.end)
                .filter(|w| text[w.clone()].starts_with(is_word_char))
                .collect()
        };
        let (x, y) = (named(a, &old), named(b, &new));
        let (mut from, mut to) = (old.start, new.start);
        if x.len() == y.len() {
            for (x, y) in x.into_iter().zip(y) {
                out.push((from..x.start, to..y.start));
                (from, to) = (x.end, y.end);
                out.push((x, y));
            }
        }
        out.push((from..old.end, to..new.end));
    };
    let (mut from, mut to) = (0, 0);
    if old.len().saturating_mul(new.len()) <= MOST {
        let same = |i: usize, j: usize| a[old[i].clone()] == b[new[j].clone()];
        let width = new.len() + 1;
        // The common length of `old[i..]` and `new[j..]`, at `i * width + j`.
        let mut common = vec![0u32; (old.len() + 1) * width];
        for i in (0..old.len()).rev() {
            for j in (0..new.len()).rev() {
                common[i * width + j] = if same(i, j) {
                    common[(i + 1) * width + j + 1] + 1
                } else {
                    common[(i + 1) * width + j].max(common[i * width + j + 1])
                };
            }
        }
        let (mut i, mut j) = (0, 0);
        while i < old.len() && j < new.len() {
            if same(i, j) {
                between(from..old[i].start, to..new[j].start);
                (from, to) = (old[i].end, new[j].end);
                (i, j) = (i + 1, j + 1);
            } else if common[(i + 1) * width + j] >= common[i * width + j + 1] {
                i += 1;
            } else {
                j += 1;
            }
        }
    }
    between(from..a.len(), to..b.len());
    out
}
