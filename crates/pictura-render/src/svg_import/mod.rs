//! Open an SVG as a layered document: the inverse of [`crate::svg_nodes`].
//!
//! `usvg` resolves the file to absolute paths; a path whose paint the shape
//! model can hold becomes a shape layer, a `<g>` a layer group, and anything
//! else is rendered alone by `resvg` into a cropped pixel layer. Constructs
//! that are skipped are reported, and no other file is ever read.

mod fonts;
mod geometry;
mod gradient;
mod scan;

use std::collections::HashMap;
use std::sync::atomic::{AtomicBool, AtomicUsize, Ordering};
use std::sync::Mutex;

use pictura_codec::ImageBudget;
use pictura_core::path::Subpath;
use pictura_core::{
    BitDepth, BlendMode, ColorMode, Document, Layer, LayerStack, PsdRect, VectorFillRule,
};
use resvg::tiny_skia::{Pixmap, Transform};
use resvg::usvg::{self, roxmltree, Group, Node};

use crate::document_ops::{empty_group, raster_layer_from_rgba};
use crate::layer_effects::StrokePosition;
use crate::{ShapeFill, ShapeStroke};

const MAX_TEXT_BYTES: usize = 256 << 20;
const MAX_NODES: u32 = 1_000_000;
const MAX_NESTING: u32 = 256;
/// Embedded SVG images inside embedded SVG images.
const MAX_EMBEDDED_DEPTH: usize = 4;
/// Half of what the PSD reader accepts; a deeper group is rasterized.
const MAX_GROUP_DEPTH: usize = 32;
const MAX_LAYERS: usize = 8_000;

/// An imported SVG and what the import left out, one line per kind.
#[derive(Debug)]
pub struct SvgImport {
    pub document: Document,
    pub warnings: Vec<String>,
}

/// Whether a file's leading bytes are an SVG's: markup whose first element is
/// `<svg>`, after any declaration, comment, or doctype.
pub fn sniff_svg(head: &[u8]) -> bool {
    let text = String::from_utf8_lossy(head);
    let mut rest = text.trim_start_matches('\u{feff}').trim_start();
    loop {
        let end = if rest.starts_with("<!--") {
            "-->"
        } else if rest.starts_with("<?") {
            "?>"
        } else if rest.starts_with("<!DOCTYPE svg") {
            // An internal subset holds `>` of its own.
            match (rest.find('['), rest.find('>')) {
                (Some(open), Some(close)) if open < close => "]>",
                _ => ">",
            }
        } else {
            break;
        };
        let Some(at) = rest.find(end) else {
            // The doctype alone names the format.
            return rest.starts_with("<!DOCTYPE svg");
        };
        rest = rest[at + end.len()..].trim_start();
    }
    rest.strip_prefix('<').is_some_and(|tag| {
        let name = tag
            .split(|c: char| c.is_whitespace() || c == '>' || c == '/')
            .next()
            .unwrap_or_default();
        name == "svg" || name.ends_with(":svg")
    })
}

/// Import SVG `bytes`. The error is a sentence fragment for the user.
pub fn import_svg(bytes: &[u8], budget: ImageBudget) -> Result<SvgImport, String> {
    if bytes.len() > MAX_TEXT_BYTES {
        return Err("the SVG is too large".into());
    }
    let text = std::str::from_utf8(bytes).map_err(|_| "the SVG is not UTF-8 text".to_string())?;
    let xml = parse_xml(text).map_err(|error| format!("the SVG is damaged: {error}"))?;

    let mut warnings = scan::skipped(&xml);
    let skipped = Skipped::default();
    let tree = parse(&xml, budget, &skipped)?;
    drop(xml);
    for warning in skipped.embedded.into_inner().unwrap_or_default() {
        if !warnings.contains(&warning) {
            warnings.push(warning);
        }
    }
    if skipped.image.load(Ordering::Relaxed) {
        warnings.push("Embedded images that could not be read were skipped.".into());
    }

    let (width, height) = canvas_size(tree.size(), budget)?;
    let mut builder = Builder {
        doc: Document::new(width, height, ColorMode::Rgb, BitDepth::Eight),
        raster_bytes_left: budget.max_alloc_bytes,
        layers: 0,
        names: HashMap::new(),
        text_without_font: skipped.font.load(Ordering::Relaxed),
        plus_lighter: false,
    };
    let mut layers = builder.children(tree.root(), 0)?;
    if layers.is_empty() {
        let blank = vec![0; width as usize * height as usize * 4];
        layers.extend(raster_layer_from_rgba(
            ColorMode::Rgb,
            "Layer 1",
            width,
            height,
            &blank,
        ));
    }
    if builder.text_without_font {
        warnings.push("Text without a usable font was skipped.".into());
    }
    if builder.plus_lighter {
        warnings.push("Plus-lighter blending was replaced with Linear Dodge (Add).".into());
    }
    let mut document = builder.doc;
    document.layers = LayerStack::from_layers(layers);
    Ok(SvgImport { document, warnings })
}

/// What `usvg` left out while it built the tree.
#[derive(Default)]
struct Skipped {
    /// An embedded image was refused or unreadable.
    image: AtomicBool,
    /// A text got no font.
    font: AtomicBool,
    /// `scan`'s report on the embedded SVG images.
    embedded: Mutex<Vec<String>>,
}

fn parse_xml(text: &str) -> Result<roxmltree::Document<'_>, roxmltree::Error> {
    roxmltree::Document::parse_with_options(
        text,
        roxmltree::ParsingOptions {
            allow_dtd: true,
            nodes_limit: MAX_NODES,
            ..Default::default()
        },
    )
}

fn parse(
    xml: &roxmltree::Document,
    budget: ImageBudget,
    skipped: &Skipped,
) -> Result<usvg::Tree, String> {
    let options = usvg::Options {
        max_depth: MAX_NESTING,
        ..Default::default()
    };
    let decode = usvg::ImageHrefResolver::default_data_resolver();
    let depth = AtomicUsize::new(0);
    let fonts = fonts::Fonts::new(&skipped.font, |db| db.load_system_fonts());
    let resolvers = usvg::Resolvers {
        image_href: usvg::ImageHrefResolver {
            resolve_data: Box::new(move |mime, data, options, resolvers| {
                let vector = mime == "image/svg+xml" || sniff_svg(&data);
                // `text/plain` makes usvg read the signature: Photoshop, and
                // our own export, spell the type `img/png`.
                let kind = if vector {
                    "image/svg+xml"
                } else {
                    "text/plain"
                };
                // resvg allocates whatever size a raster declares.
                let safe = vector || pictura_codec::probe_image(&data, budget).is_ok();
                let level = depth.fetch_add(1, Ordering::Relaxed);
                let report = (vector && level < MAX_EMBEDDED_DEPTH)
                    .then(|| parse_xml(std::str::from_utf8(&data).ok()?).ok())
                    .flatten()
                    .map(|xml| scan::skipped(&xml));
                let image = (safe && level < MAX_EMBEDDED_DEPTH)
                    .then(|| decode(kind, data, options, resolvers))
                    .flatten();
                depth.fetch_sub(1, Ordering::Relaxed);
                if image.is_none() {
                    skipped.image.store(true, Ordering::Relaxed);
                } else if let (Some(report), Ok(mut embedded)) = (report, skipped.embedded.lock()) {
                    embedded.extend(report);
                }
                image
            }),
            // The default reads local files; `scan` reports the link instead.
            resolve_string: Box::new(|_, _, _| None),
        },
        font: &fonts,
    };
    usvg::Tree::from_xmltree(xml, &options, &resolvers)
        .map_err(|error| format!("the SVG could not be read: {error}"))
}

fn canvas_size(size: usvg::Size, budget: ImageBudget) -> Result<(u32, u32), String> {
    // Unit conversion leaves a whole size a hair off, which must not add a row.
    let whole = |v: f32| (f64::from(v) - 1e-3).ceil().max(1.0);
    let (width, height) = (whole(size.width()), whole(size.height()));
    let limit = f64::from(budget.max_dimension);
    if width > limit || height > limit || width * height * 4.0 > budget.max_alloc_bytes as f64 {
        return Err(format!("its {width} x {height} pixel canvas is too large"));
    }
    Ok((width as u32, height as u32))
}

struct Builder {
    /// The document under construction. Its stack stays empty until the end;
    /// each shape layer is authored in it and taken out.
    doc: Document,
    raster_bytes_left: u64,
    layers: usize,
    names: HashMap<&'static str, u32>,
    text_without_font: bool,
    plus_lighter: bool,
}

impl Builder {
    fn children(&mut self, parent: &Group, depth: usize) -> Result<Vec<Layer>, String> {
        let mut out = Vec::new();
        for node in parent.children() {
            match node {
                Node::Path(path) => self.path(node, path, parent, &mut out)?,
                Node::Group(group) => self.group(node, group, parent, depth, &mut out)?,
                Node::Image(image) if image.is_visible() => {
                    let name = self.name(image.id(), "Image");
                    out.extend(self.raster(node, parent, name)?);
                }
                Node::Image(_) => {}
                Node::Text(text) => {
                    if text.flattened().children().is_empty() {
                        self.text_without_font = true;
                        continue;
                    }
                    if !is_visible(text.flattened()) {
                        continue;
                    }
                    let name = self.name(text.id(), "Text");
                    out.extend(self.raster(node, parent, name)?);
                }
            }
        }
        Ok(out)
    }

    fn group(
        &mut self,
        node: &Node,
        group: &Group,
        parent: &Group,
        depth: usize,
        out: &mut Vec<Layer>,
    ) -> Result<(), String> {
        let blend = self.blend(group.blend_mode());
        let clip = match group.clip_path() {
            None => None,
            Some(clip) if clip.root().children().is_empty() => return Ok(()),
            Some(clip) => match self.clip_outline(group, clip) {
                Some(outline) => Some(outline),
                None => return self.raster_group(node, group, parent, blend, out),
            },
        };
        if group.mask().is_some() || !group.filters().is_empty() || depth >= MAX_GROUP_DEPTH {
            return self.raster_group(node, group, parent, blend, out);
        }

        let mut children = self.children(group, depth + 1)?;
        if children.is_empty() {
            return Ok(());
        }
        let opacity = group.opacity().to_u8();
        let plain = opacity == 255 && blend == BlendMode::Normal && !group.isolate();
        let wraps_image = matches!(group.children(), [Node::Image(_)]);
        if clip.is_none() && children.len() == 1 && (group.id().is_empty() || wraps_image) {
            let child = &mut children[0];
            if plain || (child.opacity == 255 && child.blend == BlendMode::Normal) {
                if !plain {
                    child.opacity = opacity;
                    child.blend = blend;
                }
                if !group.id().is_empty() {
                    child.name = group.id().to_string();
                }
                out.append(&mut children);
                return Ok(());
            }
        }
        // The viewBox mapping is an unnamed group around the whole picture.
        if plain
            && clip.is_none()
            && group.id().is_empty()
            && depth == 0
            && parent.children().len() == 1
        {
            out.append(&mut children);
            return Ok(());
        }

        self.count_layer()?;
        let mut layer = empty_group(&self.name(group.id(), "Group"));
        layer.opacity = opacity;
        layer.blend = if plain && clip.is_none() {
            BlendMode::PassThrough
        } else {
            blend
        };
        if let Some((outline, rule)) = clip {
            let (width, height) = (self.doc.width, self.doc.height);
            crate::set_layer_shape_paths_with_rule(&mut layer, &outline, width, height, rule);
        }
        if let Some(stack) = layer.children_mut() {
            *stack = LayerStack::from_layers(children);
        }
        out.push(layer);
        Ok(())
    }

    fn raster_group(
        &mut self,
        node: &Node,
        group: &Group,
        parent: &Group,
        blend: BlendMode,
        out: &mut Vec<Layer>,
    ) -> Result<(), String> {
        let name = self.name(raster_id(group), "Group");
        if let Some(mut layer) = self.raster(node, parent, name)? {
            // The render holds the group's opacity; alone, it has no backdrop
            // to blend with.
            layer.blend = blend;
            out.push(layer);
        }
        Ok(())
    }

    /// The document-space outline of a clip path that is one plain path.
    fn clip_outline(
        &self,
        group: &Group,
        clip: &usvg::ClipPath,
    ) -> Option<(Vec<Subpath>, VectorFillRule)> {
        let mut root = clip.root();
        let path = loop {
            match root.children() {
                [Node::Path(path)] => break path,
                [Node::Group(inner)] if inner.clip_path().is_none() => root = inner,
                _ => return None,
            }
        };
        if clip.clip_path().is_some() {
            return None;
        }
        let transform = group
            .abs_transform()
            .pre_concat(clip.transform())
            .pre_concat(path.abs_transform());
        let outline = geometry::filled(geometry::subpaths(path.data(), transform)?);
        self.fits(&outline)
            .then(|| (outline, fill_rule(path.fill().map(|fill| fill.rule()))))
    }

    fn path(
        &mut self,
        node: &Node,
        path: &usvg::Path,
        parent: &Group,
        out: &mut Vec<Layer>,
    ) -> Result<(), String> {
        if !path.is_visible() {
            return Ok(());
        }
        let name = self.name(path.id(), "Shape");
        match self.shapes(path, &name) {
            Some(layers) => {
                for _ in &layers {
                    self.count_layer()?;
                }
                out.extend(layers);
            }
            None => out.extend(self.raster(node, parent, name)?),
        }
        Ok(())
    }

    /// `path` as one shape layer, or two when its stroke is an outline of its
    /// own. `None` when the shape model cannot hold it.
    fn shapes(&mut self, path: &usvg::Path, name: &str) -> Option<Vec<Layer>> {
        let transform = path.abs_transform();
        let outline = geometry::subpaths(path.data(), transform)?;
        let bounds = path.data().bounds();
        // A line has no interior.
        let fill = path
            .fill()
            .filter(|_| bounds.width() > 0.0 && bounds.height() > 0.0);
        let rule = fill_rule(fill.map(|fill| fill.rule()));

        if let Some(stroke) = path.stroke() {
            let over_fill = path.paint_order() == usvg::PaintOrder::FillAndStroke;
            if let Some(effect) = effect_stroke(
                stroke,
                transform,
                &outline,
                rule,
                (self.doc.width, self.doc.height),
            )
            .filter(|_| fill.is_none() || over_fill)
            {
                let paint = match fill {
                    Some(fill) => {
                        Some((self.paint(fill.paint(), transform)?, fill.opacity().to_u8()))
                    }
                    None => None,
                };
                let layer = self.shape(name, &outline, rule, paint, Some(&effect))?;
                return Some(vec![layer]);
            }
        }

        let mut layers = Vec::new();
        if let Some(fill) = fill {
            let paint = self.paint(fill.paint(), transform)?;
            let outline = geometry::filled(outline);
            layers.push(self.shape(
                name,
                &outline,
                rule,
                Some((paint, fill.opacity().to_u8())),
                None,
            )?);
        }
        if let Some(stroke) = path.stroke() {
            let paint = self.paint(stroke.paint(), transform)?;
            let outline = geometry::stroke_outline(path.data(), stroke, transform)?;
            let name = if fill.is_some() {
                format!("{name} Stroke")
            } else {
                name.to_string()
            };
            let layer = self.shape(
                &name,
                &outline,
                VectorFillRule::NonZero,
                Some((paint, stroke.opacity().to_u8())),
                None,
            )?;
            layers.push(layer);
            if path.paint_order() == usvg::PaintOrder::StrokeAndFill {
                layers.reverse();
            }
        }
        Some(layers)
    }

    /// `paint` in document space, for a path under `transform`.
    fn paint(&self, paint: &usvg::Paint, transform: Transform) -> Option<ShapeFill> {
        let (width, height) = (self.doc.width, self.doc.height);
        match paint {
            usvg::Paint::Color(c) => Some(ShapeFill::Solid([c.red, c.green, c.blue])),
            usvg::Paint::LinearGradient(g) => {
                gradient::linear(g, transform.pre_concat(g.transform()), width, height)
            }
            usvg::Paint::RadialGradient(g) => {
                gradient::radial(g, transform.pre_concat(g.transform()), width, height)
            }
            usvg::Paint::Pattern(_) => None,
        }
    }

    fn shape(
        &mut self,
        name: &str,
        outline: &[Subpath],
        rule: VectorFillRule,
        fill: Option<(ShapeFill, u8)>,
        stroke: Option<&ShapeStroke>,
    ) -> Option<Layer> {
        if !self.fits(outline) {
            return None;
        }
        let (width, height) = (self.doc.width, self.doc.height);
        let at = crate::add_shape_layer(
            &mut self.doc,
            "",
            [0, 0, 0, 255],
            name,
            outline.first()?,
            None,
        );
        let mut layer = crate::resolve_path(&self.doc, &at).cloned()?;
        self.doc.layers = LayerStack::default();
        layer.name = name.to_string();
        crate::set_layer_shape_paths_with_rule(&mut layer, outline, width, height, rule);
        crate::set_shape_fill_content(&mut layer, fill.as_ref().map(|(fill, _)| fill));
        if let Some((_, opacity)) = fill {
            layer.fill = opacity;
        }
        crate::set_shape_stroke(&mut layer, stroke);
        Some(layer)
    }

    /// Whether a path record can hold `outline`: 16-bit knot counts, and 8.24
    /// coordinates as fractions of the canvas.
    fn fits(&self, outline: &[Subpath]) -> bool {
        let (x_limit, y_limit) = (
            f64::from(self.doc.width) * 100.0,
            f64::from(self.doc.height) * 100.0,
        );
        let inside = |(x, y): (f64, f64)| x.abs() < x_limit && y.abs() < y_limit;
        !outline.is_empty()
            && outline.iter().all(|subpath| {
                subpath.points.len() <= usize::from(u16::MAX)
                    && subpath.points.iter().all(|point| {
                        inside(point.anchor)
                            && point.in_handle.is_none_or(inside)
                            && point.out_handle.is_none_or(inside)
                    })
            })
    }

    /// `node` rendered alone at document resolution, cropped to its part of
    /// the canvas; `None` when it paints nothing there.
    fn raster(
        &mut self,
        node: &Node,
        parent: &Group,
        name: String,
    ) -> Result<Option<Layer>, String> {
        let Some(bbox) = node.abs_layer_bounding_box() else {
            return Ok(None);
        };
        let clamp = |v: f32, limit: u32| f64::from(v).clamp(0.0, f64::from(limit)) as u32;
        let left = clamp(bbox.left().floor(), self.doc.width);
        let top = clamp(bbox.top().floor(), self.doc.height);
        let right = clamp(bbox.right().ceil(), self.doc.width);
        let bottom = clamp(bbox.bottom().ceil(), self.doc.height);
        if right <= left || bottom <= top {
            return Ok(None);
        }
        let (width, height) = (right - left, bottom - top);
        let too_large = || "its rasterized content is too large".to_string();
        self.raster_bytes_left = self
            .raster_bytes_left
            .checked_sub(u64::from(width) * u64::from(height) * 4)
            .ok_or_else(too_large)?;
        self.count_layer()?;
        let mut pixmap = Pixmap::new(width, height).ok_or_else(too_large)?;
        // `render_node` applies the node's own transform but not its
        // ancestors', and moves the node's box to the origin.
        let transform = Transform::from_translate(-(left as f32), -(top as f32))
            .pre_concat(parent.abs_transform())
            .pre_translate(bbox.x(), bbox.y());
        resvg::render_node(node, transform, &mut pixmap.as_mut());
        let rgba = pixmap.take_demultiplied();
        let layer = raster_layer_from_rgba(ColorMode::Rgb, &name, width, height, &rgba);
        Ok(layer.map(|mut layer| {
            layer.rect = PsdRect {
                left: left as i32,
                top: top as i32,
                right: right as i32,
                bottom: bottom as i32,
            };
            layer
        }))
    }

    fn count_layer(&mut self) -> Result<(), String> {
        self.layers += 1;
        if self.layers > MAX_LAYERS {
            return Err(format!("it needs more than {MAX_LAYERS} layers"));
        }
        Ok(())
    }

    fn name(&mut self, id: &str, kind: &'static str) -> String {
        if !id.is_empty() {
            return id.to_string();
        }
        let count = self.names.entry(kind).or_default();
        *count += 1;
        format!("{kind} {count}")
    }

    fn blend(&mut self, blend: usvg::BlendMode) -> BlendMode {
        match blend {
            usvg::BlendMode::Normal => BlendMode::Normal,
            usvg::BlendMode::Multiply => BlendMode::Multiply,
            usvg::BlendMode::Screen => BlendMode::Screen,
            usvg::BlendMode::Overlay => BlendMode::Overlay,
            usvg::BlendMode::Darken => BlendMode::Darken,
            usvg::BlendMode::Lighten => BlendMode::Lighten,
            usvg::BlendMode::ColorDodge => BlendMode::ColorDodge,
            usvg::BlendMode::ColorBurn => BlendMode::ColorBurn,
            usvg::BlendMode::HardLight => BlendMode::HardLight,
            usvg::BlendMode::SoftLight => BlendMode::SoftLight,
            usvg::BlendMode::Difference => BlendMode::Difference,
            usvg::BlendMode::Exclusion => BlendMode::Exclusion,
            usvg::BlendMode::Hue => BlendMode::Hue,
            usvg::BlendMode::Saturation => BlendMode::Saturation,
            usvg::BlendMode::Color => BlendMode::Color,
            usvg::BlendMode::Luminosity => BlendMode::Luminosity,
            usvg::BlendMode::PlusLighter => {
                self.plus_lighter = true;
                BlendMode::LinearDodge
            }
        }
    }
}

/// The `id` for a rasterized group. `usvg` wraps a masked or filtered element
/// in an unnamed group of its own.
fn raster_id(mut group: &Group) -> &str {
    while group.id().is_empty() {
        match group.children() {
            [Node::Group(inner)] => group = inner,
            [only] => return only.id(),
            _ => break,
        }
    }
    group.id()
}

fn is_visible(group: &Group) -> bool {
    group.children().iter().any(|node| match node {
        Node::Group(inner) => is_visible(inner),
        Node::Path(path) => path.is_visible(),
        Node::Image(image) => image.is_visible(),
        Node::Text(text) => is_visible(text.flattened()),
    })
}

fn fill_rule(rule: Option<usvg::FillRule>) -> VectorFillRule {
    match rule {
        Some(usvg::FillRule::EvenOdd) => VectorFillRule::EvenOdd,
        Some(usvg::FillRule::NonZero) | None => VectorFillRule::NonZero,
    }
}

/// `stroke` as a Stroke layer effect when the two paint the same pixels. The
/// effect grows the matte with a square kernel of whole pixels, half to each
/// side, which is a mitred stroke only along horizontal and vertical edges of
/// the filled area, and only where neither side leaves the canvas.
fn effect_stroke(
    stroke: &usvg::Stroke,
    transform: Transform,
    outline: &[Subpath],
    rule: VectorFillRule,
    canvas: (u32, u32),
) -> Option<ShapeStroke> {
    let usvg::Paint::Color(color) = stroke.paint() else {
        return None;
    };
    let scale = geometry::uniform_scale(transform)?;
    let width = f64::from(stroke.width().get()) * scale;
    let pixels = width.round();
    let exact = (width - pixels).abs() < 1e-3 && (2.0..=250.0).contains(&pixels);
    let matches = exact
        && (pixels as u32).is_multiple_of(2)
        && stroke.opacity().to_u8() == 255
        && stroke.dasharray().is_none()
        && stroke.linejoin() == usvg::LineJoin::Miter
        && geometry::is_axis_aligned(outline)
        && geometry::is_inside(outline, pixels / 2.0, canvas)
        && geometry::edges_bound_fill(outline, rule);
    matches.then(|| {
        ShapeStroke::solid(
            [color.red, color.green, color.blue],
            pixels as u32,
            StrokePosition::Center,
        )
    })
}

#[cfg(test)]
mod tests;
