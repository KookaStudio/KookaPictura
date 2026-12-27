//! The document-level named-style edit: one validated style-sheet change plus
//! the applied-reference rewrite and the type re-resolution it owns.

use pictura_core::{
    CharacterOverrides, Document, Layer, LayerStack, NamedStyleAttrs, ResolvedStyle, StyleError,
};

/// One named character or paragraph style edit. `from == to` writes attributes
/// in place; a different `to` renames the style first.
pub struct NamedStyleEdit<'a> {
    pub from: &'a str,
    pub to: &'a str,
    pub attrs: NamedStyleAttrs,
}

/// Apply `edit` as one validated document operation. On `Err` nothing changed;
/// on success the sheet, every applying layer's reference (groups included), and
/// the re-resolved type content changed together. A document whose type layers
/// cannot be re-set keeps its rendered content.
pub fn edit_named_style(doc: &mut Document, edit: NamedStyleEdit<'_>) -> Result<(), StyleError> {
    let NamedStyleEdit { from, to, attrs } = edit;
    let paragraph = matches!(&attrs, NamedStyleAttrs::Paragraph { .. });
    let mut paths = Vec::new();
    if crate::type_layers_editable(doc) {
        if paragraph && from == pictura_core::BASIC_PARAGRAPH {
            applied_layer_paths(&doc.layers, "", &mut paths);
        } else {
            styled_layer_paths(&doc.layers, "", from, paragraph, &mut paths);
        }
    }
    let before: Vec<_> = paths.iter().map(|path| resolved(doc, path)).collect();
    doc.text_styles.edit_style(from, to, attrs)?;
    if from != to {
        rename_applied(&mut doc.layers, from, to, paragraph);
    }
    for (path, before) in paths.iter().zip(before) {
        re_resolve_layer(doc, path, before);
    }
    Ok(())
}

/// The style the layer at `path` takes from its applied styles and overrides.
fn resolved(doc: &Document, path: &str) -> Option<ResolvedStyle> {
    let layer = crate::resolve_path(doc, path)?;
    Some(doc.text_styles.resolve(
        &layer.type_overrides,
        layer.applied_character_style.as_deref(),
        layer.applied_paragraph_style.as_deref(),
    ))
}

/// Re-resolve the type layer at `path`, preserving its manual overrides, after
/// an edit to the style it inherits or applies. Its runs take what the edit
/// changed since `before` and keep their other differences.
fn re_resolve_layer(doc: &mut Document, path: &str, before: Option<ResolvedStyle>) {
    let (Some(before), Some(after)) = (before, resolved(doc, path)) else {
        return;
    };
    let Some(mut spec) = crate::resolve_path(doc, path).and_then(crate::type_layer_spec) else {
        return;
    };
    let changed = CharacterOverrides::between(&before.character, &after.character);
    crate::type_runs::set_on_runs(&mut spec, &changed, &CharacterOverrides::default());
    spec.character = after.character;
    spec.paragraph = after.paragraph;
    crate::replace_type_layer(doc, path, &spec);
}

fn styled_layer_paths(
    layers: &[Layer],
    prefix: &str,
    name: &str,
    paragraph: bool,
    out: &mut Vec<String>,
) {
    for (i, layer) in layers.iter().enumerate() {
        let path = if prefix.is_empty() {
            i.to_string()
        } else {
            format!("{prefix}/{i}")
        };
        if layer.is_group() {
            styled_layer_paths(layer.children(), &path, name, paragraph, out);
            continue;
        }
        let matches = if paragraph {
            layer.applied_paragraph_style.as_deref() == Some(name)
        } else {
            layer.applied_character_style.as_deref() == Some(name)
        };
        if matches {
            out.push(path);
        }
    }
}

/// Every leaf type layer that applies a character or paragraph style, groups
/// included. Such a layer inherits `Basic Paragraph` as its base, so editing the
/// default style can change it. A layer with no applied style is deliberately
/// excluded: its authored attributes are local formatting, not a style
/// reference, so re-resolving it would clobber them.
fn applied_layer_paths(layers: &[Layer], prefix: &str, out: &mut Vec<String>) {
    for (i, layer) in layers.iter().enumerate() {
        let path = if prefix.is_empty() {
            i.to_string()
        } else {
            format!("{prefix}/{i}")
        };
        if layer.is_group() {
            applied_layer_paths(layer.children(), &path, out);
            continue;
        }
        if layer.applied_paragraph_style.is_some() || layer.applied_character_style.is_some() {
            out.push(path);
        }
    }
}

fn rename_applied(layers: &mut LayerStack, from: &str, to: &str, paragraph: bool) {
    for layer in layers {
        if layer.is_group() {
            rename_applied(layer.children_mut().expect("group"), from, to, paragraph);
            continue;
        }
        if paragraph {
            if layer.applied_paragraph_style.as_deref() == Some(from) {
                layer.applied_paragraph_style = Some(to.to_string());
            }
        } else if layer.applied_character_style.as_deref() == Some(from) {
            layer.applied_character_style = Some(to.to_string());
        }
    }
}

#[cfg(test)]
mod tests;
