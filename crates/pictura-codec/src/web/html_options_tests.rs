use super::*;

#[test]
fn output_html_formatting_is_applied() {
    let source = [test_cell("left.gif", 0)];
    let config = SliceHtmlOptions {
        title: "title",
        image_dir: "",
        layout: SliceLayout::Table,
    };
    let settings = HtmlOutputSettings {
        tag_case: 1,
        attribute_case: 1,
        indentation: 0,
        line_ending: 1,
        comments: false,
        always_alt: false,
        quote_attributes: false,
        close_tags: false,
        zero_margins: false,
        ..HtmlOutputSettings::default()
    };
    let html = slice_html_with_settings(2, 1, &source, &config, &settings);
    assert!(
        html.contains("<IMG SRC=left.gif WIDTH=1 HEIGHT=1"),
        "{html}"
    );
    assert!(html.contains("\r\n<TR>\r\n"), "{html}");
    assert!(!html.contains("ALT="), "{html}");
    assert!(!html.contains("LEFTMARGIN"), "{html}");
    assert!(!html.contains("<!--"), "{html}");

    let xhtml = slice_html_with_settings(
        2,
        1,
        &source,
        &config,
        &HtmlOutputSettings {
            xhtml: true,
            ..settings
        },
    );
    assert!(xhtml.contains("<html xmlns=\"http://www.w3.org/1999/xhtml\">"));
    assert!(xhtml.contains("<img src=\"left.gif\""));
    assert!(xhtml.contains(" />"));
}

fn test_cell(name: &str, x: u32) -> SliceCell {
    SliceCell {
        name: name.into(),
        x,
        y: 0,
        width: 1,
        height: 1,
    }
}

#[test]
fn output_layout_options_are_applied() {
    let source = [test_cell("right.gif", 1)];
    let mut config = SliceHtmlOptions {
        title: "title",
        image_dir: "img",
        layout: SliceLayout::Table,
    };
    let mut settings = HtmlOutputSettings {
        empty_cells: 2,
        spacer_cells: 2,
        td_dimensions: 1,
        ..HtmlOutputSettings::default()
    };
    let html = slice_html_with_settings(2, 1, &source, &config, &settings);
    assert!(
        html.contains("<td width=\"1\" height=\"1\" nowrap"),
        "{html}"
    );
    assert!(html.contains("spacer.gif"), "{html}");
    config.layout = SliceLayout::Css;
    for (mode, expected) in [
        (0, "#right {"),
        (1, "style=\"position:absolute"),
        (2, ".right {"),
    ] {
        settings.css_reference = mode;
        let html = slice_html_with_settings(2, 1, &source, &config, &settings);
        assert!(html.contains(expected), "{html}");
        assert!(html.contains("left:1px"), "{html}");
    }
}
