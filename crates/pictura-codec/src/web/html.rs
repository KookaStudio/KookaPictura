//! HTML/CSS for Save for Web slices in their original canvas positions.

use std::collections::{BTreeMap, HashSet};
use std::fmt::Write as _;

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct SliceCell {
    pub name: String,
    pub x: u32,
    pub y: u32,
    pub width: u32,
    pub height: u32,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum SliceLayout {
    Table,
    Css,
}

pub struct SliceHtmlOptions<'a> {
    pub title: &'a str,
    pub image_dir: &'a str,
    pub layout: SliceLayout,
}

#[derive(Debug, Default)]
pub struct SliceHtmlMetadata {
    pub url: String,
    pub target: String,
    pub message: String,
    pub alt: String,
    pub cell_text: String,
    pub no_image: bool,
}

#[derive(Debug)]
pub struct HtmlOutputSettings {
    pub xhtml: bool,
    pub tag_case: i32,
    pub attribute_case: i32,
    pub indentation: i32,
    pub line_ending: i32,
    pub comments: bool,
    pub always_alt: bool,
    pub quote_attributes: bool,
    pub close_tags: bool,
    pub zero_margins: bool,
    pub empty_cells: i32,
    pub td_dimensions: i32,
    pub spacer_cells: i32,
    pub css_reference: i32,
    pub background_color: String,
    pub background_image: String,
    pub tile_background: bool,
    pub copyright: String,
    pub metadata: BTreeMap<String, SliceHtmlMetadata>,
}

impl Default for HtmlOutputSettings {
    fn default() -> Self {
        Self {
            xhtml: false,
            tag_case: 0,
            attribute_case: 0,
            indentation: 2,
            line_ending: 0,
            comments: true,
            always_alt: true,
            quote_attributes: true,
            close_tags: false,
            zero_margins: true,
            empty_cells: 2,
            td_dimensions: 0,
            spacer_cells: 4,
            css_reference: 0,
            background_color: "#FFFFFF".into(),
            background_image: String::new(),
            tile_background: false,
            copyright: String::new(),
            metadata: BTreeMap::new(),
        }
    }
}

struct Markup<'a> {
    text: String,
    settings: &'a HtmlOutputSettings,
}

impl Markup<'_> {
    fn indent(&mut self, depth: usize) {
        if self.settings.indentation < 0 {
            self.text.extend(std::iter::repeat_n('\t', depth));
        } else {
            let width = self.settings.indentation.clamp(0, 8) as usize;
            self.text.extend(std::iter::repeat_n(' ', depth * width));
        }
    }

    fn tag(&mut self, name: &str, attributes: &[(&str, String)], void: bool) {
        self.text.push('<');
        let lower = self.settings.xhtml;
        self.text.push_str(&ch_cased(
            name,
            if lower { 0 } else { self.settings.tag_case },
        ));
        for (attr, value) in attributes {
            self.text.push(' ');
            self.text.push_str(&ch_cased(
                attr,
                if lower {
                    0
                } else {
                    self.settings.attribute_case
                },
            ));
            self.text.push('=');
            let quote = lower
                || self.settings.quote_attributes
                || value.is_empty()
                || value
                    .chars()
                    .any(|c| c.is_whitespace() || "\"'\x60=<>".contains(c));
            if quote {
                self.text.push('"');
            }
            self.text.push_str(&escape_text(value));
            if quote {
                self.text.push('"');
            }
        }
        if void && (self.settings.xhtml || self.settings.close_tags) {
            self.text.push_str(" /");
        }
        self.text.push('>');
    }

    fn end(&mut self, name: &str) {
        self.text.push_str("</");
        self.text.push_str(&ch_cased(
            name,
            if self.settings.xhtml {
                0
            } else {
                self.settings.tag_case
            },
        ));
        self.text.push('>');
    }

    fn comment(&mut self, text: &str) {
        if self.settings.comments {
            writeln!(self.text, "<!-- {} -->", text.replace("--", "- -")).expect("string");
        }
    }
}

fn ch_cased(name: &str, mode: i32) -> String {
    match mode {
        1 => name.to_ascii_uppercase(),
        2 => {
            let mut styled = name.to_ascii_lowercase();
            if let Some(first) = styled.get_mut(..1) {
                first.make_ascii_uppercase();
            }
            styled
        }
        _ => name.to_ascii_lowercase(),
    }
}

pub fn slice_html(
    width: u32,
    height: u32,
    cells: &[SliceCell],
    options: &SliceHtmlOptions,
) -> String {
    slice_html_with_settings(
        width,
        height,
        cells,
        options,
        &HtmlOutputSettings::default(),
    )
}

pub fn slice_html_with_settings(
    width: u32,
    height: u32,
    cells: &[SliceCell],
    options: &SliceHtmlOptions,
    settings: &HtmlOutputSettings,
) -> String {
    let cells: Vec<&SliceCell> = cells
        .iter()
        .filter(|cell| cell.width > 0 && cell.height > 0 && cell.x < width && cell.y < height)
        .collect();
    let mut html = Markup {
        text: String::new(),
        settings,
    };
    if settings.xhtml {
        html.text.push_str("<!DOCTYPE html PUBLIC \"-//W3C//DTD XHTML 1.0 Transitional//EN\" \"http://www.w3.org/TR/xhtml1/DTD/xhtml1-transitional.dtd\">\n");
        html.tag(
            "html",
            &[("xmlns", "http://www.w3.org/1999/xhtml".into())],
            false,
        );
    } else {
        html.tag("html", &[], false);
    }
    html.text.push('\n');
    html.tag("head", &[], false);
    html.text.push('\n');
    html.tag("title", &[], false);
    html.text.push_str(&escape_text(options.title));
    html.end("title");
    html.text.push('\n');
    html.tag(
        "meta",
        &[
            ("http-equiv", "Content-Type".into()),
            ("content", "text/html; charset=utf-8".into()),
        ],
        true,
    );
    html.text.push('\n');
    let css_ids = css_ids(&cells);
    if options.layout == SliceLayout::Css
        && settings.css_reference != 1
        && !settings.tile_background
    {
        push_css_style(&mut html, width, height, &cells, &css_ids);
    }
    html.end("head");
    html.text.push('\n');

    let mut attributes = Vec::new();
    if let Some(color) = hex_color(&settings.background_color) {
        attributes.push(("bgcolor", color.to_owned()));
    }
    let background = safe_url(&settings.background_image).map(str::to_owned);
    if let Some(background) = background {
        attributes.push(("background", background));
    }
    if settings.zero_margins {
        if settings.xhtml {
            attributes.push(("style", "margin:0".into()));
        } else {
            attributes.extend(
                ["leftmargin", "topmargin", "marginwidth", "marginheight"]
                    .map(|name| (name, "0".into())),
            );
        }
    }
    html.tag("body", &attributes, false);
    html.text.push('\n');
    html.comment(&format!(
        "Save for Web Slices ({})",
        escape_text(options.title)
    ));
    if !settings.copyright.is_empty() {
        html.comment(&escape_text(&settings.copyright));
    }
    if !settings.tile_background {
        match options.layout {
            SliceLayout::Table => push_table(&mut html, width, height, &cells, options.image_dir),
            SliceLayout::Css => push_css_body(
                &mut html,
                width,
                height,
                &cells,
                &css_ids,
                options.image_dir,
            ),
        }
    }
    html.comment("End Save for Web Slices");
    html.end("body");
    html.text.push('\n');
    html.end("html");
    html.text.push('\n');
    match settings.line_ending {
        1 => html.text.replace('\n', "\r\n"),
        2 => html.text.replace('\n', "\r"),
        _ => html.text,
    }
}

fn is_no_image(settings: &HtmlOutputSettings, cell: &SliceCell) -> bool {
    settings
        .metadata
        .get(&cell.name)
        .is_some_and(|metadata| metadata.no_image)
}

fn push_cell(html: &mut Markup<'_>, cell: &SliceCell, image_dir: &str) {
    let settings = html.settings;
    let metadata = settings.metadata.get(&cell.name);
    if let Some(metadata) = metadata.filter(|metadata| metadata.no_image) {
        html.text.push_str(&escape_text(&metadata.cell_text));
        return;
    }
    let link = metadata.and_then(|m| safe_url(&m.url));
    if let Some(link) = link {
        let mut attrs = vec![("href", link.into())];
        if let Some(metadata) = metadata {
            if !metadata.target.is_empty() {
                attrs.push(("target", metadata.target.clone()));
            }
            if metadata.target.eq_ignore_ascii_case("_blank") {
                attrs.push(("rel", "noopener noreferrer".into()));
            }
            if !metadata.message.is_empty() {
                attrs.push(("title", metadata.message.clone()));
            }
        }
        html.tag("a", &attrs, false);
    }
    let mut attrs = vec![
        ("src", image_url(image_dir, &cell.name)),
        ("width", cell.width.to_string()),
        ("height", cell.height.to_string()),
    ];
    let alt = metadata.map_or("", |metadata| metadata.alt.as_str());
    if html.settings.always_alt || html.settings.xhtml || !alt.is_empty() {
        attrs.push(("alt", alt.to_owned()));
    }
    attrs.push(("style", "display:block".into()));
    html.tag("img", &attrs, true);
    if link.is_some() {
        html.end("a");
    }
}

fn grid(width: u32, height: u32, cells: &[&SliceCell]) -> (Vec<u32>, Vec<u32>) {
    let mut xs = vec![0, width];
    let mut ys = vec![0, height];
    for cell in cells {
        xs.extend([cell.x, cell.x.saturating_add(cell.width).min(width)]);
        ys.extend([cell.y, cell.y.saturating_add(cell.height).min(height)]);
    }
    xs.sort_unstable();
    xs.dedup();
    ys.sort_unstable();
    ys.dedup();
    (xs, ys)
}

pub fn slice_needs_spacer(
    width: u32,
    height: u32,
    cells: &[SliceCell],
    settings: &HtmlOutputSettings,
) -> bool {
    let cells: Vec<_> = cells
        .iter()
        .filter(|cell| cell.width > 0 && cell.height > 0)
        .collect();
    let (xs, ys) = grid(width, height, &cells);
    spacer_columns(settings.spacer_cells, &cells, &xs, &ys)
        || (settings.empty_cells <= 1
            && cells
                .iter()
                .map(|cell| u64::from(cell.width) * u64::from(cell.height))
                .sum::<u64>()
                < u64::from(width) * u64::from(height))
}

fn spacer_columns(mode: i32, cells: &[&SliceCell], xs: &[u32], ys: &[u32]) -> bool {
    matches!(mode, 2 | 3)
        || (matches!(mode, 0 | 1)
            && cells.iter().any(|cell| {
                xs.binary_search(&cell.x).is_ok_and(|x| {
                    xs.get(x + 1)
                        .is_some_and(|edge| *edge < cell.x.saturating_add(cell.width))
                }) || ys.binary_search(&cell.y).is_ok_and(|y| {
                    ys.get(y + 1)
                        .is_some_and(|edge| *edge < cell.y.saturating_add(cell.height))
                })
            }))
}

fn blank_cell(html: &mut Markup<'_>, width: u32, height: u32, image_dir: &str, spacer: bool) {
    let format = html.settings.empty_cells;
    let dims = || [("width", width.to_string()), ("height", height.to_string())];
    let mut attrs = Vec::new();
    if !spacer && matches!(format, 1 | 2) {
        attrs.extend(dims());
    }
    if !spacer && format == 2 && !html.settings.xhtml {
        attrs.push(("nowrap", "nowrap".into()));
    }
    html.tag("td", &attrs, false);
    if spacer || format <= 1 {
        let mut attrs = vec![
            ("src", image_url(image_dir, "spacer.gif")),
            ("alt", String::new()),
        ];
        if spacer || format == 0 {
            attrs.extend(dims());
        }
        html.tag("img", &attrs, true);
    } else {
        html.text.push_str("&#160;");
    }
    html.end("td");
}

fn spacer_row(html: &mut Markup<'_>, xs: &[u32], image_dir: &str) {
    html.indent(1);
    html.tag("tr", &[], false);
    for edge in xs.windows(2) {
        blank_cell(html, edge[1] - edge[0], 1, image_dir, true);
    }
    blank_cell(html, 1, 1, image_dir, true);
    html.end("tr");
    html.text.push('\n');
}

fn push_table(
    html: &mut Markup<'_>,
    width: u32,
    height: u32,
    cells: &[&SliceCell],
    image_dir: &str,
) {
    let (xs, ys) = grid(width, height, cells);
    let spacers = spacer_columns(html.settings.spacer_cells, cells, &xs, &ys);
    let bottom_spacer = matches!(html.settings.spacer_cells, 1 | 3);
    html.tag(
        "table",
        &[
            ("id", "Table_01".into()),
            ("width", width.to_string()),
            ("height", height.to_string()),
            ("border", "0".into()),
            ("cellpadding", "0".into()),
            ("cellspacing", "0".into()),
        ],
        false,
    );
    html.text.push('\n');
    if spacers && !bottom_spacer {
        spacer_row(html, &xs, image_dir);
    }
    for (yi, band) in ys.windows(2).enumerate() {
        let top = band[0];
        html.indent(1);
        html.tag("tr", &[], false);
        html.text.push('\n');
        let mut xi = 0;
        while xi + 1 < xs.len() {
            let left = xs[xi];
            let hit = cells.iter().find(|cell| {
                cell.x <= left
                    && cell.y <= top
                    && cell.x.saturating_add(cell.width) > left
                    && cell.y.saturating_add(cell.height) > top
            });
            if let Some(cell) = hit {
                let right = cell.x.saturating_add(cell.width).min(width);
                let end_x = xs.binary_search(&right).unwrap_or(xi + 1);
                if cell.y == top && cell.x == left {
                    let bottom = cell.y.saturating_add(cell.height).min(height);
                    let end_y = ys.binary_search(&bottom).unwrap_or(yi + 1);
                    let mut attrs = Vec::new();
                    if end_x > xi + 1 {
                        attrs.push(("colspan", (end_x - xi).to_string()));
                    }
                    if end_y > yi + 1 {
                        attrs.push(("rowspan", (end_y - yi).to_string()));
                    }
                    if html.settings.td_dimensions == 1
                        || (html.settings.td_dimensions == 0 && is_no_image(html.settings, cell))
                    {
                        attrs.extend([
                            ("width", cell.width.to_string()),
                            ("height", cell.height.to_string()),
                        ]);
                    }
                    html.indent(2);
                    html.tag("td", &attrs, false);
                    push_cell(html, cell, image_dir);
                    html.end("td");
                    html.text.push('\n');
                }
                xi = end_x.max(xi + 1);
            } else {
                html.indent(2);
                blank_cell(html, xs[xi + 1] - left, band[1] - top, image_dir, false);
                html.text.push('\n');
                xi += 1;
            }
        }
        if spacers {
            html.indent(2);
            blank_cell(html, 1, band[1] - top, image_dir, true);
            html.text.push('\n');
        }
        html.indent(1);
        html.end("tr");
        html.text.push('\n');
    }
    if spacers && bottom_spacer {
        spacer_row(html, &xs, image_dir);
    }
    html.end("table");
    html.text.push('\n');
}

fn wrapper_style(width: u32, height: u32) -> String {
    format!("position:relative; left:0px; top:0px; width:{width}px; height:{height}px;")
}

fn cell_style(cell: &SliceCell) -> String {
    format!(
        "position:absolute; left:{}px; top:{}px; width:{}px; height:{}px;",
        cell.x, cell.y, cell.width, cell.height
    )
}

fn push_css_style(
    html: &mut Markup<'_>,
    width: u32,
    height: u32,
    cells: &[&SliceCell],
    ids: &[String],
) {
    html.tag("style", &[("type", "text/css".into())], false);
    html.text.push('\n');
    let selector = if html.settings.css_reference == 2 {
        "."
    } else {
        "#"
    };
    writeln!(
        html.text,
        "{selector}Table_01 {{ {} }}",
        wrapper_style(width, height)
    )
    .expect("string");
    for (cell, id) in cells.iter().zip(ids) {
        writeln!(html.text, "{selector}{id} {{ {} }}", cell_style(cell)).expect("string");
    }
    html.end("style");
    html.text.push('\n');
}

fn push_css_body(
    html: &mut Markup<'_>,
    width: u32,
    height: u32,
    cells: &[&SliceCell],
    ids: &[String],
    image_dir: &str,
) {
    let attribute = |id: &str, style: String| match html.settings.css_reference {
        1 => ("style", style),
        2 => ("class", id.into()),
        _ => ("id", id.into()),
    };
    let wrapper = attribute("Table_01", wrapper_style(width, height));
    let attributes: Vec<_> = cells
        .iter()
        .zip(ids)
        .map(|(cell, id)| attribute(id, cell_style(cell)))
        .collect();
    html.tag("div", &[wrapper], false);
    html.text.push('\n');
    for (cell, attr) in cells.iter().zip(attributes) {
        html.indent(1);
        html.tag("div", &[attr], false);
        push_cell(html, cell, image_dir);
        html.end("div");
        html.text.push('\n');
    }
    html.end("div");
    html.text.push('\n');
}

fn hex_color(color: &str) -> Option<&str> {
    (color.len() == 7
        && color.starts_with('#')
        && color.as_bytes()[1..].iter().all(u8::is_ascii_hexdigit))
    .then_some(color)
}

fn safe_url(url: &str) -> Option<&str> {
    let url = url.trim();
    if url.is_empty() || url.contains('\\') || url.chars().any(char::is_control) {
        return None;
    }
    let head = url.split(['/', '?', '#']).next().unwrap_or("");
    if let Some((scheme, _)) = head.split_once(':') {
        if !["https", "http", "mailto", "tel", "ftp"]
            .iter()
            .any(|allowed| scheme.eq_ignore_ascii_case(allowed))
        {
            return None;
        }
    }
    Some(url)
}

fn escape_text(text: &str) -> String {
    let mut out = String::with_capacity(text.len());
    for c in text.chars() {
        match c {
            '&' => out.push_str("&amp;"),
            '<' => out.push_str("&lt;"),
            '>' => out.push_str("&gt;"),
            '"' => out.push_str("&quot;"),
            '\'' => out.push_str("&#39;"),
            _ => out.push(c),
        }
    }
    out
}

fn image_url(image_dir: &str, name: &str) -> String {
    let path = if image_dir.is_empty() {
        name.to_owned()
    } else {
        format!("{image_dir}/{name}")
    };
    let mut out = String::with_capacity(path.len());
    for byte in path.bytes() {
        if byte.is_ascii_alphanumeric() || matches!(byte, b'-' | b'.' | b'_' | b'~' | b'/') {
            out.push(byte as char);
        } else {
            write!(out, "%{byte:02X}").expect("string");
        }
    }
    out
}

fn css_ids(cells: &[&SliceCell]) -> Vec<String> {
    let mut used = HashSet::from(["Table_01".to_owned()]);
    cells
        .iter()
        .map(|cell| {
            let stem = cell
                .name
                .rsplit_once('.')
                .map_or(cell.name.as_str(), |(stem, _)| stem);
            let mut raw = stem
                .chars()
                .map(|ch| {
                    if ch.is_ascii_alphanumeric() || matches!(ch, '-' | '_') {
                        ch
                    } else {
                        '_'
                    }
                })
                .collect::<String>();
            if raw.is_empty() || raw.starts_with('-') || raw.as_bytes()[0].is_ascii_digit() {
                raw.insert_str(0, "s_");
            }
            let mut id = raw.clone();
            let mut suffix = 2;
            while !used.insert(id.clone()) {
                id = format!("{raw}_{suffix}");
                suffix += 1;
            }
            id
        })
        .collect()
}

#[cfg(test)]
#[path = "html_options_tests.rs"]
mod options_tests;
#[cfg(test)]
mod tests {
    use super::*;

    fn cell(name: &str, x: u32, y: u32, width: u32, height: u32) -> SliceCell {
        SliceCell {
            name: name.to_string(),
            x,
            y,
            width,
            height,
        }
    }

    #[test]
    fn html_table_grid() {
        let cells = [
            cell("a.gif", 0, 0, 2, 2),
            cell("b.gif", 2, 0, 2, 2),
            cell("c.gif", 0, 2, 2, 2),
            cell("d.gif", 2, 2, 2, 2),
        ];
        let html = slice_html(
            4,
            4,
            &cells,
            &SliceHtmlOptions {
                title: "Doc",
                image_dir: "images",
                layout: SliceLayout::Table,
            },
        );
        assert!(html.contains("<table id=\"Table_01\" width=\"4\" height=\"4\""));
        assert!(html.contains("<title>Doc</title>"));
        assert_eq!(html.matches("<img src=\"images/").count(), 4);
        assert_eq!(html.matches("style=\"display:block\"").count(), 4);
        assert!(html.contains("src=\"images/a.gif\" width=\"2\" height=\"2\""));
        assert!(html.contains("<!-- Save for Web Slices (Doc) -->"));
        assert!(html.contains("<!-- End Save for Web Slices -->"));
    }

    #[test]
    fn html_table_spans_a_tall_slice() {
        let cells = [
            cell("tall.gif", 0, 0, 2, 4),
            cell("top.gif", 2, 0, 2, 2),
            cell("bottom.gif", 2, 2, 2, 2),
        ];
        let html = slice_html(
            4,
            4,
            &cells,
            &SliceHtmlOptions {
                title: "Doc",
                image_dir: "images",
                layout: SliceLayout::Table,
            },
        );
        assert!(html.contains("rowspan=\"2\""));
        assert!(html.contains("tall.gif"));
    }

    #[test]
    fn html_css_grid() {
        let cells = [cell("a.gif", 0, 0, 2, 2), cell("b.gif", 2, 0, 2, 2)];
        let html = slice_html(
            4,
            2,
            &cells,
            &SliceHtmlOptions {
                title: "Doc",
                image_dir: "images",
                layout: SliceLayout::Css,
            },
        );
        assert!(!html.contains("<table"));
        assert!(html.contains(
            "#Table_01 { position:relative; left:0px; top:0px; width:4px; height:2px; }"
        ));
        assert!(
            html.contains("#a { position:absolute; left:0px; top:0px; width:2px; height:2px; }")
        );
        assert!(
            html.contains("#b { position:absolute; left:2px; top:0px; width:2px; height:2px; }")
        );
        assert!(html.contains("<div id=\"Table_01\">"));
        assert_eq!(html.matches("<img src=\"images/").count(), 2);
        assert_eq!(html.matches("style=\"display:block\"").count(), 2);
    }

    #[test]
    fn css_id_prefixes_a_leading_digit() {
        let cells = [cell("3d.gif", 0, 0, 2, 2)];
        let html = slice_html(
            2,
            2,
            &cells,
            &SliceHtmlOptions {
                title: "Doc",
                image_dir: "images",
                layout: SliceLayout::Css,
            },
        );
        assert!(html.contains("#s_3d {"));
        assert!(!html.contains("#3d {"));
    }

    #[test]
    fn html_escaping() {
        let cells = [cell("slice 1&.gif", 0, 0, 2, 2)];
        let html = slice_html(
            2,
            2,
            &cells,
            &SliceHtmlOptions {
                title: "a&\"<>",
                image_dir: "im ages",
                layout: SliceLayout::Css,
            },
        );
        assert!(html.contains("a&amp;&quot;&lt;&gt;"));
        assert!(html.contains("im%20ages/slice%201%26.gif"));
        assert!(html.contains("#slice_1_"));
    }

    #[test]
    fn zero_area_cells_are_omitted() {
        let cells = [cell("a.gif", 0, 0, 2, 2), cell("zero.gif", 2, 0, 0, 2)];
        let html = slice_html(
            2,
            2,
            &cells,
            &SliceHtmlOptions {
                title: "Doc",
                image_dir: "images",
                layout: SliceLayout::Table,
            },
        );
        assert!(html.contains("a.gif"));
        assert!(!html.contains("zero.gif"));
    }
}
