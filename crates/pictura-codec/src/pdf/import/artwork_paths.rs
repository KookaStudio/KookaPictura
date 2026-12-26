//! The painted paths of a PDF's first page, for Paste As Paths and Shape Layer
//! (`interop/vector-paste-as`, #1789).
//!
//! A small content-stream interpreter: graphics-state save/restore, `cm`, the
//! path construction operators and the painting operators, following Form
//! XObjects through their `/Matrix`. A path ended by `n` only sets a clip and
//! is dropped; text and images are ignored. Approximate: CS6 builds these
//! destinations from Illustrator's private clipboard data, not from the PDF.

use std::collections::HashSet;

use pictura_core::path::{PathPoint, Subpath};

use super::images::{collect_pages, content_bytes, is_delimiter, is_space, skip_dict, skip_string};
use super::objects::{decode_stream, inline_image_at, Dict, Object, PdfObjects};

/// The most content-stream operators read, forms included.
const MAX_OPERATORS: usize = 1_000_000;
/// The most anchors kept across every subpath.
const MAX_ANCHORS: usize = 200_000;
/// The deepest Form XObject nesting followed.
const MAX_FORM_DEPTH: u32 = 16;
/// The deepest `q` nesting tracked; deeper saves are ignored.
const MAX_SAVE_DEPTH: usize = 256;

type Matrix = [f64; 6];

const IDENTITY: Matrix = [1.0, 0.0, 0.0, 1.0, 0.0, 0.0];

/// The painted subpaths of `pdf`'s first page in default user space (points,
/// y up). `None` when the file cannot be read, is encrypted, has no page, or
/// exceeds the operator or anchor limits; an empty list when nothing is
/// painted as a path.
pub fn artwork_paths(pdf: &[u8]) -> Option<Vec<Subpath>> {
    let file = PdfObjects::parse(pdf)?;
    if file.encrypted() {
        return None;
    }
    let catalog = file.resolve_dict(file.trailer.get("Root"))?;
    let mut pages = Vec::new();
    collect_pages(
        &file,
        catalog.get("Pages")?,
        Default::default(),
        &mut pages,
        &mut HashSet::new(),
        0,
    );
    let page = pages.into_iter().next()?;
    let mut reader = Reader {
        file: &file,
        operators: 0,
        anchors: 0,
        out: Vec::new(),
    };
    if let Some(data) = page.contents.as_ref().and_then(|c| content_bytes(&file, c)) {
        let resources = file.resolve_dict(page.resources.as_ref());
        reader.run(&data, resources, IDENTITY, 0)?;
    }
    Some(reader.out)
}

/// `inner` applied first, then `outer`: PDF's `inner × outer`.
fn concat(inner: &Matrix, outer: &Matrix) -> Matrix {
    let [a, b, c, d, e, f] = *inner;
    let [a2, b2, c2, d2, e2, f2] = *outer;
    [
        a * a2 + b * c2,
        a * b2 + b * d2,
        c * a2 + d * c2,
        c * b2 + d * d2,
        e * a2 + f * c2 + e2,
        e * b2 + f * d2 + f2,
    ]
}

fn apply(m: &Matrix, x: f64, y: f64) -> (f64, f64) {
    (m[0] * x + m[2] * y + m[4], m[1] * x + m[3] * y + m[5])
}

fn corner(anchor: (f64, f64)) -> PathPoint {
    PathPoint {
        anchor,
        in_handle: None,
        out_handle: None,
        smooth: false,
    }
}

enum Token<'a> {
    Number(f64),
    Name(&'a [u8]),
    Operator(&'a [u8]),
    Other,
}

/// Tokenizes one decoded content stream; inline images are skipped whole.
struct Tokens<'a> {
    data: &'a [u8],
    at: usize,
}

impl<'a> Iterator for Tokens<'a> {
    type Item = Token<'a>;

    fn next(&mut self) -> Option<Token<'a>> {
        let data = self.data;
        loop {
            let &b = data.get(self.at)?;
            match b {
                b'%' => {
                    while self.at < data.len() && data[self.at] != b'\n' && data[self.at] != b'\r' {
                        self.at += 1;
                    }
                }
                b if is_space(b) => self.at += 1,
                b'(' => {
                    self.at = skip_string(data, self.at);
                    return Some(Token::Other);
                }
                b'<' if data.get(self.at + 1) == Some(&b'<') => {
                    self.at = skip_dict(data, self.at);
                    return Some(Token::Other);
                }
                b'<' => {
                    while self.at < data.len() && data[self.at] != b'>' {
                        self.at += 1;
                    }
                    self.at = (self.at + 1).min(data.len());
                    return Some(Token::Other);
                }
                b'/' => {
                    self.at += 1;
                    let start = self.at;
                    self.skip_word();
                    return Some(Token::Name(&data[start..self.at]));
                }
                b if is_delimiter(b) => {
                    self.at += 1;
                    return Some(Token::Other);
                }
                _ => {
                    let start = self.at;
                    self.skip_word();
                    let word = &data[start..self.at];
                    if matches!(word[0], b'+' | b'-' | b'.' | b'0'..=b'9') {
                        let number = std::str::from_utf8(word)
                            .ok()
                            .and_then(|text| text.parse::<f64>().ok())
                            .filter(|value| value.is_finite());
                        return Some(number.map_or(Token::Other, Token::Number));
                    }
                    if word == b"BI" {
                        // Malformed inline data leaves the rest untokenizable.
                        let (_, _, end) = inline_image_at(data, self.at)?;
                        self.at = end;
                        return Some(Token::Other);
                    }
                    return Some(Token::Operator(word));
                }
            }
        }
    }
}

impl Tokens<'_> {
    fn skip_word(&mut self) {
        while self
            .data
            .get(self.at)
            .is_some_and(|b| !is_space(*b) && !is_delimiter(*b))
        {
            self.at += 1;
        }
    }
}

struct Reader<'f> {
    file: &'f PdfObjects,
    operators: usize,
    anchors: usize,
    out: Vec<Subpath>,
}

/// The path under construction, already in default user space.
#[derive(Default)]
struct Building {
    done: Vec<Subpath>,
    open: Option<Subpath>,
}

impl Building {
    fn start(&mut self, at: (f64, f64)) {
        self.flush();
        self.open = Some(Subpath {
            points: vec![corner(at)],
            closed: false,
        });
    }

    fn flush(&mut self) {
        if let Some(subpath) = self.open.take() {
            self.done.push(subpath);
        }
    }

    fn last(&self) -> Option<(f64, f64)> {
        self.open
            .as_ref()
            .and_then(|s| s.points.last())
            .map(|p| p.anchor)
    }

    /// A segment ending at `to`, curved by `c1` leaving the current point and
    /// `c2` arriving at `to`.
    fn segment(&mut self, c1: Option<(f64, f64)>, c2: Option<(f64, f64)>, to: (f64, f64)) {
        let Some(subpath) = self.open.as_mut() else {
            return;
        };
        if let Some(last) = subpath.points.last_mut() {
            last.out_handle = c1.filter(|c| *c != last.anchor);
        }
        let mut point = corner(to);
        point.in_handle = c2.filter(|c| *c != to);
        subpath.points.push(point);
    }

    /// Close the open subpath; an explicit final segment back to the start
    /// merges into the first anchor.
    fn close(&mut self) {
        let Some(subpath) = self.open.as_mut() else {
            return;
        };
        close_subpath(subpath);
        self.flush();
    }

    fn take(&mut self, fill: bool) -> Vec<Subpath> {
        if fill {
            if let Some(subpath) = self.open.as_mut() {
                close_subpath(subpath);
            }
        }
        self.flush();
        let mut done = std::mem::take(&mut self.done);
        if fill {
            done.iter_mut().for_each(close_subpath);
        }
        done.retain(|s| s.points.len() >= 2);
        done
    }
}

fn close_subpath(subpath: &mut Subpath) {
    if subpath.closed {
        return;
    }
    subpath.closed = true;
    let n = subpath.points.len();
    if n > 2 && subpath.points[n - 1].anchor == subpath.points[0].anchor {
        let last = subpath.points.pop().expect("n > 2");
        subpath.points[0].in_handle = last.in_handle;
    }
}

impl Reader<'_> {
    /// Interpret one content stream; `None` once a limit is exceeded.
    fn run(
        &mut self,
        data: &[u8],
        resources: Option<&Dict>,
        start: Matrix,
        depth: u32,
    ) -> Option<()> {
        let mut ctm = start;
        let mut saved: Vec<Matrix> = Vec::new();
        let mut operands: Vec<Token> = Vec::new();
        let mut path = Building::default();
        for token in (Tokens { data, at: 0 }) {
            let Token::Operator(op) = token else {
                operands.push(token);
                continue;
            };
            self.operators += 1;
            if self.operators > MAX_OPERATORS {
                return None;
            }
            let numbers: Vec<f64> = operands
                .iter()
                .filter_map(|t| match t {
                    Token::Number(n) => Some(*n),
                    _ => None,
                })
                .collect();
            let tail =
                |count: usize| (numbers.len() >= count).then(|| &numbers[numbers.len() - count..]);
            let point = |x: f64, y: f64| apply(&ctm, x, y);
            match op {
                b"q" if saved.len() < MAX_SAVE_DEPTH => saved.push(ctm),
                b"Q" => {
                    if let Some(previous) = saved.pop() {
                        ctm = previous;
                    }
                }
                b"cm" => {
                    if let Some(&[a, b, c, d, e, f]) = tail(6) {
                        ctm = concat(&[a, b, c, d, e, f], &ctm);
                    }
                }
                b"m" => {
                    if let Some(&[x, y]) = tail(2) {
                        path.start(point(x, y));
                        self.count(1)?;
                    }
                }
                b"l" => {
                    if let Some(&[x, y]) = tail(2) {
                        path.segment(None, None, point(x, y));
                        self.count(1)?;
                    }
                }
                b"c" => {
                    if let Some(&[x1, y1, x2, y2, x3, y3]) = tail(6) {
                        path.segment(Some(point(x1, y1)), Some(point(x2, y2)), point(x3, y3));
                        self.count(1)?;
                    }
                }
                b"v" => {
                    if let Some(&[x2, y2, x3, y3]) = tail(4) {
                        let from = path.last();
                        path.segment(from, Some(point(x2, y2)), point(x3, y3));
                        self.count(1)?;
                    }
                }
                b"y" => {
                    if let Some(&[x1, y1, x3, y3]) = tail(4) {
                        let to = point(x3, y3);
                        path.segment(Some(point(x1, y1)), Some(to), to);
                        self.count(1)?;
                    }
                }
                b"re" => {
                    if let Some(&[x, y, w, h]) = tail(4) {
                        path.start(point(x, y));
                        path.segment(None, None, point(x + w, y));
                        path.segment(None, None, point(x + w, y + h));
                        path.segment(None, None, point(x, y + h));
                        path.close();
                        self.count(4)?;
                    }
                }
                b"h" => path.close(),
                b"S" | b"f" | b"F" | b"f*" | b"B" | b"B*" => {
                    let fill = op != b"S";
                    self.out.extend(path.take(fill));
                }
                b"s" | b"b" | b"b*" => {
                    path.close();
                    self.out.extend(path.take(true));
                }
                b"n" => {
                    path.take(false);
                }
                b"Do" => {
                    if let Some(Token::Name(name)) = operands.last() {
                        self.form(name, resources, &ctm, depth)?;
                    }
                }
                _ => {}
            }
            operands.clear();
        }
        Some(())
    }

    fn count(&mut self, anchors: usize) -> Option<()> {
        self.anchors += anchors;
        (self.anchors <= MAX_ANCHORS).then_some(())
    }

    /// Run the Form XObject `name` under `ctm`; images and unknown names are
    /// skipped.
    fn form(
        &mut self,
        name: &[u8],
        resources: Option<&Dict>,
        ctm: &Matrix,
        depth: u32,
    ) -> Option<()> {
        if depth >= MAX_FORM_DEPTH {
            return Some(());
        }
        let file = self.file;
        let Some(xobjects) = resources.and_then(|r| file.resolve_dict(r.get("XObject"))) else {
            return Some(());
        };
        let Some((_, entry)) = xobjects.0.iter().find(|(key, _)| key == name) else {
            return Some(());
        };
        let Object::Stream(dict, data) = file.resolve(entry) else {
            return Some(());
        };
        if !dict.get("Subtype").is_some_and(|s| s.is_name("Form")) {
            return Some(());
        }
        let Some(content) = decode_stream(file, dict, data) else {
            return Some(());
        };
        let matrix = match dict.get("Matrix").map(|m| file.resolve(m)) {
            Some(Object::Array(items)) if items.len() == 6 => {
                let mut m = IDENTITY;
                for (slot, item) in m.iter_mut().zip(items) {
                    *slot = match file.resolve(item) {
                        Object::Int(v) => *v as f64,
                        Object::Real(v) if v.is_finite() => *v,
                        _ => return Some(()),
                    };
                }
                m
            }
            _ => IDENTITY,
        };
        let inner = file.resolve_dict(dict.get("Resources")).or(resources);
        self.run(&content, inner, concat(&matrix, ctm), depth + 1)
    }
}

#[cfg(test)]
#[path = "artwork_paths_tests.rs"]
mod tests;
