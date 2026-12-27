#pragma once

#include "theme.h"
#include "accessibility.h"

#include <QtGui/QColor>

namespace pictura {

struct Ramp {
    // Text and accent colours are constant across brightness levels.
    QColor content;
    QColor contentBody;
    QColor contentControl;
    // The tint for bundled SVG glyphs, independent of the shared text colour.
    QColor icon;
    QColor selection;
    QColor contentOnSelection;
    QColor surfaceTooltip;
    QColor contentTooltip;
    QColor contentLink;
    QColor contentDisabled;
    // The drop/insertion accent (CS6's #2a7fff), constant across levels.
    QColor accent;
    // Inline warning and info text (a `notice` widget): dark text on yellow,
    // constant across levels so it stands out on every theme.
    QColor surfaceNotice;
    QColor contentNotice;
    // Surfaces. Level 1 holds the explicit CS6 dark swatches; the other levels
    // derive from them by shifting every surface with `shade(level - 1)`.
    QColor surfaceRecessed;
    QColor surface;
    QColor surfaceTabActive;
    QColor surfaceCanvas;
    QColor surfaceHeader;
    QColor surfaceMenuBar;
    QColor surfaceOptionsBar;
    QColor borderOptionsBar;
    QColor surfacePanel;
    QColor surfaceColorFooter;
    QColor layerSelected;
    QColor contentLayerSelected;
    QColor borderSubtle;
    QColor borderHeader;
    QColor borderColumn;
    QColor borderTab;
    QColor borderDisabled;
    QColor surfaceField;
    QColor border;
    QColor surfaceInput;
    QColor borderInput;
    QColor surfaceControl;
    QColor borderControl;
    QColor surfaceControlPressed;
    QColor surfaceControlActive;
    QColor borderControlHover;
    QColor surfaceHover;
    QColor surfaceControlHover;
    // Custom-painted graph surfaces (curve editor, spectrum, histogram,
    // navigator) so their greys track the ramp instead of being literals.
    QColor graphFill;
    QColor graphAxis;
    // Tabs and input fields are borderless in Flamingo; the other families
    // keep the shared one-pixel outline.
    int tabBorderWidth = 1;
    int inputBorderWidth = 1;
    // Set by `rampFor`.
    QColor surfaceColorFooterField;
    int barTopRuleWidth = 1;
};

// The default-brightness (level 1) palette. Other levels are derived from it.
const Ramp kLevel1Ramp = {
    QColor(224, 224, 224),    // content
    QColor(224, 224, 224),    // contentBody
    QColor(224, 224, 224),    // contentControl
    QColor(255, 255, 255),    // icon
    QColor(61, 111, 153),     // selection
    QColor(255, 255, 255),    // contentOnSelection
    QColor(58, 58, 58),       // surfaceTooltip
    QColor(232, 232, 232),    // contentTooltip
    QColor(111, 168, 220),    // contentLink
    QColor(104, 104, 104),    // contentDisabled
    QColor(0x2a, 0x7f, 0xff), // accent
    QColor(0xf2, 0xd0, 0x4b), // surfaceNotice
    QColor(0x1e, 0x1e, 0x1e), // contentNotice
    QColor(0x36, 0x36, 0x36), // surfaceRecessed
    QColor(0x4d, 0x4d, 0x4d), // surface
    QColor(0x4d, 0x4d, 0x4d), // surfaceTabActive
    QColor(0x1f, 0x1f, 0x1f), // surfaceCanvas
    QColor(0x36, 0x36, 0x36), // surfaceHeader
    QColor(0x4d, 0x4d, 0x4d), // surfaceMenuBar
    QColor(0x4d, 0x4d, 0x4d), // surfaceOptionsBar
    QColor(0x2e, 0x2e, 0x2e), // borderOptionsBar
    QColor(0x4d, 0x4d, 0x4d), // surfacePanel
    QColor(),                 // surfaceColorFooter (the surface; see rampFor)
    QColor(),                 // layerSelected (derived from surfaceRecessed)
    QColor(),                 // contentLayerSelected (falls back to contentOnSelection)
    QColor(0x40, 0x40, 0x40), // borderSubtle
    QColor(),                 // borderHeader (derived from surfaceHeader)
    QColor(),                 // borderColumn (falls back to borderSubtle)
    QColor(),                 // borderTab (falls back to border)
    QColor(),                 // borderDisabled (falls back to border)
    QColor(0x40, 0x40, 0x40), // surfaceField
    QColor(0x2e, 0x2e, 0x2e), // border
    QColor(0x3b, 0x3b, 0x3b), // surfaceInput
    QColor(0x59, 0x59, 0x59), // borderInput
    QColor(0x3b, 0x3b, 0x3b), // surfaceControl
    QColor(0x59, 0x59, 0x59), // borderControl
    QColor(0x30, 0x30, 0x30), // surfaceControlPressed
    QColor(0x2e, 0x2e, 0x2e), // surfaceControlActive
    QColor(0x59, 0x59, 0x59), // borderControlHover
    QColor(),                 // surfaceHover (filled in rampFor)
    QColor(),                 // surfaceControlHover (filled in rampFor)
    QColor(0x55, 0x55, 0x55), // graphFill
    QColor(0x80, 0x80, 0x80), // graphAxis
};

// The midnight family's default-brightness (level 1) palette: a deep-blue dark
// ramp sampled from the issue's reference screenshot. Derived levels and shades
// use the dark family's lighter direction.
const Ramp kMidnight1Ramp = {
    QColor(0xe2, 0xea, 0xf4), // content
    QColor(0xe2, 0xea, 0xf4), // contentBody
    QColor(0xe2, 0xea, 0xf4), // contentControl
    QColor(255, 255, 255),    // icon
    QColor(0x24, 0x58, 0x92), // selection
    QColor(255, 255, 255),    // contentOnSelection
    QColor(0x0c, 0x1c, 0x30), // surfaceTooltip
    QColor(0xe2, 0xea, 0xf4), // contentTooltip
    QColor(0x6f, 0xa8, 0xdc), // contentLink
    QColor(0x5a, 0x76, 0x96), // contentDisabled
    QColor(0x2a, 0x7f, 0xff), // accent
    QColor(0xf2, 0xd0, 0x4b), // surfaceNotice
    QColor(0x1e, 0x1e, 0x1e), // contentNotice
    QColor(0x14, 0x2f, 0x4c), // surfaceRecessed
    QColor(0x17, 0x3a, 0x61), // surface
    QColor(0x17, 0x3a, 0x61), // surfaceTabActive
    QColor(0x0f, 0x20, 0x33), // surfaceCanvas
    QColor(0x14, 0x2f, 0x4c), // surfaceHeader
    QColor(0x17, 0x3a, 0x61), // surfaceMenuBar
    QColor(0x14, 0x2f, 0x4c), // surfaceOptionsBar
    QColor(0xff, 0x3d, 0x9a), // borderOptionsBar
    QColor(0x17, 0x3a, 0x61), // surfacePanel
    QColor(0x10, 0x2c, 0x49), // surfaceColorFooter
    QColor(),                 // layerSelected (derived from surfaceRecessed)
    QColor(),                 // contentLayerSelected (falls back to contentOnSelection)
    QColor(0x23, 0x4a, 0x73), // borderSubtle
    QColor(),                 // borderHeader (derived from surfaceHeader)
    QColor(),                 // borderColumn (falls back to borderSubtle)
    QColor(),                 // borderTab (falls back to border)
    QColor(),                 // borderDisabled (falls back to border)
    QColor(0x17, 0x33, 0x55), // surfaceField
    QColor(0x0b, 0x1a, 0x2b), // border
    QColor(0x10, 0x2c, 0x49), // surfaceInput
    QColor(0x2c, 0x58, 0x87), // borderInput
    QColor(0x1b, 0x42, 0x6e), // surfaceControl
    QColor(0x2c, 0x58, 0x87), // borderControl
    QColor(0x10, 0x2a, 0x46), // surfaceControlPressed
    QColor(0x0e, 0x24, 0x40), // surfaceControlActive
    QColor(0x3a, 0x6f, 0xa3), // borderControlHover
    QColor(),                 // surfaceHover (filled in rampFor)
    QColor(),                 // surfaceControlHover (filled in rampFor)
    QColor(0x23, 0x4a, 0x73), // graphFill
    QColor(0x6f, 0x8f, 0xb5), // graphAxis
};

// The light family's default-brightness (level 1) palette: the dark ramp's role
// keys with light surfaces and dark text/icons. Derived levels and shades use
// the per-family direction in `rampFor`/`tokens`.
const Ramp kLight1Ramp = {
    QColor(43, 43, 43),       // content
    QColor(43, 43, 43),       // contentBody
    QColor(43, 43, 43),       // contentControl
    QColor(0x2b, 0x2b, 0x2b), // icon
    QColor(61, 111, 153),     // selection
    QColor(255, 255, 255),    // contentOnSelection
    QColor(0xf0, 0xf0, 0xf0), // surfaceTooltip
    QColor(43, 43, 43),       // contentTooltip
    QColor(0x1a, 0x5f, 0xa8), // contentLink
    QColor(0x9a, 0x9a, 0x9a), // contentDisabled
    QColor(0x2a, 0x7f, 0xff), // accent
    QColor(0xf2, 0xd0, 0x4b), // surfaceNotice
    QColor(0x1e, 0x1e, 0x1e), // contentNotice
    QColor(0xd9, 0xd9, 0xd9), // surfaceRecessed
    QColor(0xe4, 0xe4, 0xe4), // surface
    QColor(0xf0, 0xf0, 0xf0), // surfaceTabActive
    QColor(0xf0, 0xf0, 0xf0), // surfaceCanvas
    QColor(0xd0, 0xd0, 0xd0), // surfaceHeader
    QColor(0xe4, 0xe4, 0xe4), // surfaceMenuBar
    QColor(0xe4, 0xe4, 0xe4), // surfaceOptionsBar
    QColor(0xb0, 0xb0, 0xb0), // borderOptionsBar
    QColor(0xe4, 0xe4, 0xe4), // surfacePanel
    QColor(),                 // surfaceColorFooter (the surface; see rampFor)
    QColor(),                 // layerSelected (derived from surfaceRecessed)
    QColor(),                 // contentLayerSelected (falls back to contentOnSelection)
    QColor(0xc0, 0xc0, 0xc0), // borderSubtle
    QColor(),                 // borderHeader (derived from surfaceHeader)
    QColor(),                 // borderColumn (falls back to borderSubtle)
    QColor(),                 // borderTab (falls back to border)
    QColor(),                 // borderDisabled (falls back to border)
    QColor(0xff, 0xff, 0xff), // surfaceField
    QColor(0xb0, 0xb0, 0xb0), // border
    QColor(0xff, 0xff, 0xff), // surfaceInput
    QColor(0xa0, 0xa0, 0xa0), // borderInput
    QColor(0xed, 0xed, 0xed), // surfaceControl
    QColor(0xa0, 0xa0, 0xa0), // borderControl
    QColor(0xd0, 0xd0, 0xd0), // surfaceControlPressed
    QColor(0xd0, 0xd0, 0xd0), // surfaceControlActive
    QColor(0xa0, 0xa0, 0xa0), // borderControlHover
    QColor(),                 // surfaceHover (filled in rampFor)
    QColor(),                 // surfaceControlHover (filled in rampFor)
    QColor(0xf5, 0xf5, 0xf5), // graphFill
    QColor(0x80, 0x80, 0x80), // graphAxis
};

// The sand family's default-brightness (level 1) palette: warm beige and cream
// surfaces with dark-brown text/icons, sampled from the reference screenshot.
// Derived levels and shades use the light family's darker direction.
const Ramp kSand1Ramp = {
    QColor(0x3a, 0x2e, 0x22), // content
    QColor(0x3a, 0x2e, 0x22), // contentBody
    QColor(0x3a, 0x2e, 0x22), // contentControl
    QColor(0x3a, 0x2e, 0x22), // icon
    QColor(0xb9, 0x6a, 0x2b), // selection
    QColor(0xff, 0xf9, 0xf4), // contentOnSelection
    QColor(0xf4, 0xe9, 0xd8), // surfaceTooltip
    QColor(0x3a, 0x2e, 0x22), // contentTooltip
    QColor(0xa8, 0x5a, 0x1f), // contentLink
    QColor(0xa0, 0x90, 0x7e), // contentDisabled
    QColor(0xff, 0x8a, 0x2a), // accent
    QColor(0xf2, 0xd0, 0x4b), // surfaceNotice
    QColor(0x1e, 0x1e, 0x1e), // contentNotice
    QColor(0xe2, 0xcf, 0xb7), // surfaceRecessed
    QColor(0xf1, 0xe3, 0xd3), // surface
    QColor(0xf1, 0xe3, 0xd3), // surfaceTabActive
    QColor(0xde, 0xcf, 0xbb), // surfaceCanvas
    QColor(0xe2, 0xcf, 0xb7), // surfaceHeader
    QColor(0xce, 0x9b, 0x78), // surfaceMenuBar
    QColor(0xf1, 0xe3, 0xd3), // surfaceOptionsBar
    QColor(0xff, 0xa3, 0x48), // borderOptionsBar
    QColor(0xde, 0xcd, 0xb5), // surfacePanel
    QColor(0xd4, 0xbb, 0x9f), // surfaceColorFooter
    QColor(0xe1, 0xc7, 0xae), // layerSelected
    QColor(0x3a, 0x2e, 0x22), // contentLayerSelected
    QColor(0xcb, 0xb8, 0x9f), // borderSubtle
    QColor(),                 // borderHeader (derived from surfaceHeader)
    QColor(),                 // borderColumn (falls back to borderSubtle)
    QColor(),                 // borderTab (falls back to border)
    QColor(),                 // borderDisabled (falls back to border)
    QColor(0xd6, 0xc2, 0xa7), // surfaceField
    QColor(0xa8, 0x8f, 0x72), // border
    QColor(0xfd, 0xf6, 0xec), // surfaceInput
    QColor(0xbf, 0xa9, 0x8f), // borderInput
    QColor(0xf4, 0xe9, 0xd8), // surfaceControl
    QColor(0xbf, 0xa9, 0x8f), // borderControl
    QColor(0xd8, 0xc3, 0xa8), // surfaceControlPressed
    QColor(0xd8, 0xc3, 0xa8), // surfaceControlActive
    QColor(0xa8, 0x8d, 0x70), // borderControlHover
    QColor(),                 // surfaceHover (filled in rampFor)
    QColor(),                 // surfaceControlHover (filled in rampFor)
    QColor(0xcb, 0xb8, 0x9f), // graphFill
    QColor(0x8a, 0x75, 0x60), // graphAxis
};

// The business-class family's default-brightness (level 1) palette: dark
// charcoal chrome with muted gold borders separating sections, sampled from
// the reference screenshot. Derived levels and shades use the dark direction.
const Ramp kBusinessClass1Ramp = {
    QColor(0xe2, 0xe2, 0xe2), // content
    QColor(0xe2, 0xe2, 0xe2), // contentBody
    QColor(0xe2, 0xe2, 0xe2), // contentControl
    QColor(0xf0, 0xf0, 0xf0), // icon
    QColor(0x4e, 0x4f, 0x53), // selection
    QColor(255, 255, 255),    // contentOnSelection
    QColor(0x1b, 0x1d, 0x20), // surfaceTooltip
    QColor(0xe6, 0xe6, 0xe6), // contentTooltip
    QColor(0xc9, 0xb4, 0x58), // contentLink
    QColor(0x6e, 0x70, 0x75), // contentDisabled
    QColor(0xc9, 0xb4, 0x58), // accent
    QColor(0xf2, 0xd0, 0x4b), // surfaceNotice
    QColor(0x1e, 0x1e, 0x1e), // contentNotice
    QColor(0x25, 0x27, 0x2b), // surfaceRecessed
    QColor(0x2e, 0x30, 0x34), // surface
    QColor(0x2e, 0x30, 0x34), // surfaceTabActive
    QColor(0x1f, 0x21, 0x25), // surfaceCanvas
    QColor(0x25, 0x27, 0x28), // surfaceHeader
    QColor(0x2d, 0x2f, 0x33), // surfaceMenuBar
    QColor(0x2e, 0x30, 0x34), // surfaceOptionsBar
    QColor(0xbd, 0xac, 0x50), // borderOptionsBar
    QColor(0x2e, 0x30, 0x34), // surfacePanel
    QColor(0x29, 0x2b, 0x2f), // surfaceColorFooter
    QColor(0x4e, 0x4f, 0x53), // layerSelected
    QColor(0xf5, 0xf5, 0xf5), // contentLayerSelected
    QColor(0x7a, 0x72, 0x42), // borderSubtle
    QColor(0xbd, 0xac, 0x50), // borderHeader
    QColor(0x3f, 0x42, 0x47), // borderColumn
    QColor(0x3f, 0x42, 0x47), // borderTab
    QColor(0x4a, 0x4d, 0x52), // borderDisabled
    QColor(0x28, 0x2a, 0x2e), // surfaceField
    QColor(0xbd, 0xac, 0x50), // border
    QColor(0x26, 0x28, 0x2c), // surfaceInput
    QColor(0x55, 0x57, 0x5c), // borderInput
    QColor(0x30, 0x32, 0x36), // surfaceControl
    QColor(0x55, 0x57, 0x5c), // borderControl
    QColor(0x24, 0x26, 0x2a), // surfaceControlPressed
    QColor(0x22, 0x24, 0x28), // surfaceControlActive
    QColor(0x8b, 0x82, 0x47), // borderControlHover
    QColor(),                 // surfaceHover (filled in rampFor)
    QColor(),                 // surfaceControlHover (filled in rampFor)
    QColor(0x3a, 0x3c, 0x41), // graphFill
    QColor(0x8a, 0x8d, 0x92), // graphAxis
};

// The flamingo family's default-brightness (level 1) palette: light-gray
// chrome and workspace with lavender-gray chrome strips, soft lavender
// selection surfaces, purple/pink accents, and lavender section borders.
// Derived levels and shades use the light family's darker direction.
const Ramp kFlamingo1Ramp = {
    QColor(0x2b, 0x2b, 0x2b), // content
    QColor(0x2b, 0x2b, 0x2b), // contentBody
    QColor(0x2b, 0x2b, 0x2b), // contentControl
    QColor(0x3b, 0x33, 0x45), // icon
    QColor(0x8e, 0x5f, 0xae), // selection
    QColor(255, 255, 255),    // contentOnSelection
    QColor(0x3b, 0x33, 0x45), // surfaceTooltip
    QColor(0xf7, 0xf2, 0xfa), // contentTooltip
    QColor(0x7d, 0x4f, 0x9c), // contentLink
    QColor(0xa3, 0x9a, 0xaa), // contentDisabled
    QColor(0xd9, 0x6a, 0xa0), // accent
    QColor(0xf2, 0xd0, 0x4b), // surfaceNotice
    QColor(0x1e, 0x1e, 0x1e), // contentNotice
    QColor(0xd9, 0xd2, 0xe1), // surfaceRecessed
    QColor(0xe4, 0xe4, 0xe4), // surface
    QColor(0xe4, 0xe4, 0xe4), // surfaceTabActive
    QColor(0xd9, 0xd9, 0xd9), // surfaceCanvas
    QColor(0xdc, 0xd9, 0xe1), // surfaceHeader
    QColor(0xd9, 0xd2, 0xe1), // surfaceMenuBar
    QColor(0xe4, 0xe4, 0xe4), // surfaceOptionsBar
    QColor(0xc3, 0xb2, 0xd6), // borderOptionsBar
    QColor(0xdc, 0xd9, 0xe1), // surfacePanel
    QColor(0xd8, 0xce, 0xdf), // surfaceColorFooter
    QColor(0xd8, 0xce, 0xdf), // layerSelected
    QColor(0x2b, 0x2b, 0x2b), // contentLayerSelected
    QColor(0xd4, 0xc7, 0xdf), // borderSubtle
    QColor(0xc3, 0xb2, 0xd6), // borderHeader
    QColor(0xcb, 0xc0, 0xd8), // borderColumn
    QColor(0xcb, 0xc0, 0xd8), // borderTab
    QColor(0xd4, 0xce, 0xdb), // borderDisabled
    QColor(0xec, 0xe8, 0xf2), // surfaceField
    QColor(0xc3, 0xb2, 0xd6), // border
    QColor(0xf4, 0xf2, 0xf7), // surfaceInput
    QColor(0xbc, 0xaa, 0xcf), // borderInput
    QColor(0xec, 0xe9, 0xf0), // surfaceControl
    QColor(0xc8, 0xc0, 0xd2), // borderControl
    QColor(0xd8, 0xce, 0xdf), // surfaceControlPressed
    QColor(0xd8, 0xce, 0xdf), // surfaceControlActive
    QColor(0xa9, 0x8c, 0xc0), // borderControlHover
    QColor(),                 // surfaceHover (filled in rampFor)
    QColor(),                 // surfaceControlHover (filled in rampFor)
    QColor(0xcb, 0xc0, 0xd8), // graphFill
    QColor(0x8f, 0x82, 0xa0), // graphAxis
    0,                        // tab border width
    0,                        // input border width
};

// The corrosion family's default-brightness (level 1) palette: dark earthy
// brown chrome and workspace with muted taupe surfaces and rust/copper accents,
// sampled from the reference screenshot. Derived levels and shades use the dark
// direction.
const Ramp kCorrosion1Ramp = {
    QColor(0xe2, 0xd9, 0xcd), // content
    QColor(0xdd, 0xd4, 0xc7), // contentBody
    QColor(0xe2, 0xd9, 0xcd), // contentControl
    QColor(0xe6, 0xde, 0xd3), // icon
    QColor(0x8a, 0x5a, 0x3c), // selection
    QColor(0xff, 0xf8, 0xf0), // contentOnSelection
    QColor(0x2b, 0x22, 0x1d), // surfaceTooltip
    QColor(0xe6, 0xdd, 0xd1), // contentTooltip
    QColor(0xd6, 0xa8, 0x78), // contentLink
    QColor(0xa6, 0x9a, 0x8d), // contentDisabled
    QColor(0xc4, 0x7b, 0x4a), // accent
    QColor(0xf2, 0xd0, 0x4b), // surfaceNotice
    QColor(0x1e, 0x1e, 0x1e), // contentNotice
    QColor(0x62, 0x56, 0x4b), // surfaceRecessed
    QColor(0x7d, 0x70, 0x60), // surface
    QColor(0x7d, 0x70, 0x60), // surfaceTabActive
    QColor(0x42, 0x38, 0x34), // surfaceCanvas
    QColor(0x65, 0x58, 0x4e), // surfaceHeader
    QColor(0x45, 0x39, 0x34), // surfaceMenuBar
    QColor(0x7d, 0x70, 0x5e), // surfaceOptionsBar
    QColor(0x62, 0x56, 0x49), // borderOptionsBar
    QColor(0x7b, 0x72, 0x60), // surfacePanel
    QColor(0x6e, 0x62, 0x55), // surfaceColorFooter
    QColor(0x95, 0x88, 0x7b), // layerSelected
    QColor(0xf7, 0xf2, 0xea), // contentLayerSelected
    QColor(0x6a, 0x5d, 0x51), // borderSubtle
    QColor(0x5b, 0x4f, 0x45), // borderHeader
    QColor(0x65, 0x58, 0x4e), // borderColumn
    QColor(0x5c, 0x50, 0x46), // borderTab
    QColor(0x6e, 0x62, 0x55), // borderDisabled
    QColor(0x74, 0x67, 0x59), // surfaceField
    QColor(0x5a, 0x4e, 0x44), // border
    QColor(0x6a, 0x5e, 0x51), // surfaceInput
    QColor(0x8b, 0x7d, 0x6e), // borderInput
    QColor(0x6f, 0x63, 0x56), // surfaceControl
    QColor(0x8b, 0x7d, 0x6e), // borderControl
    QColor(0x5f, 0x53, 0x48), // surfaceControlPressed
    QColor(0x59, 0x4e, 0x44), // surfaceControlActive
    QColor(0xa3, 0x94, 0x83), // borderControlHover
    QColor(),                 // surfaceHover (filled in rampFor)
    QColor(),                 // surfaceControlHover (filled in rampFor)
    QColor(0x6b, 0x5e, 0x52), // graphFill
    QColor(0xa3, 0x95, 0x85), // graphAxis
};

inline Ramp rampFor(Theme::ThemeFamily family, int level)
{
    const Ramp* base = &kLevel1Ramp;
    switch (family) {
    case Theme::ThemeFamily::Light:
        base = &kLight1Ramp;
        break;
    case Theme::ThemeFamily::Midnight:
        base = &kMidnight1Ramp;
        break;
    case Theme::ThemeFamily::Sand:
        base = &kSand1Ramp;
        break;
    case Theme::ThemeFamily::BusinessClass:
        base = &kBusinessClass1Ramp;
        break;
    case Theme::ThemeFamily::Flamingo:
        base = &kFlamingo1Ramp;
        break;
    case Theme::ThemeFamily::Corrosion:
        base = &kCorrosion1Ramp;
        break;
    case Theme::ThemeFamily::Dark:
        break;
    }
    Ramp ramp = *base;
    const int steps = level - Theme::kDefaultLevel;
    QColor* surfaces[] = {
        &ramp.surfaceRecessed,       &ramp.surface,              &ramp.surfaceTabActive,
        &ramp.surfaceCanvas,         &ramp.surfaceHeader,        &ramp.surfaceMenuBar,
        &ramp.surfaceOptionsBar,     &ramp.borderOptionsBar,     &ramp.surfacePanel,
        &ramp.surfaceColorFooter,    &ramp.borderSubtle,         &ramp.surfaceField,
        &ramp.border,                &ramp.surfaceInput,         &ramp.borderInput,
        &ramp.surfaceControl,        &ramp.borderControl,        &ramp.surfaceControlPressed,
        &ramp.surfaceControlActive,  &ramp.borderControlHover,   &ramp.graphFill,
        &ramp.graphAxis,
    };
    for (QColor* surface : surfaces) {
        *surface = Theme::shade(*surface, steps);
    }
    if (ramp.layerSelected.isValid()) {
        ramp.layerSelected = Theme::shade(ramp.layerSelected, steps);
    }
    if (ramp.borderHeader.isValid()) {
        ramp.borderHeader = Theme::shade(ramp.borderHeader, steps);
    }
    if (ramp.borderColumn.isValid()) {
        ramp.borderColumn = Theme::shade(ramp.borderColumn, steps);
    }
    if (ramp.borderTab.isValid()) {
        ramp.borderTab = Theme::shade(ramp.borderTab, steps);
    }
    if (ramp.borderDisabled.isValid()) {
        ramp.borderDisabled = Theme::shade(ramp.borderDisabled, steps);
    }
    if (Theme::isClassicFamily(family)) {
        ramp.surfaceColorFooter = ramp.surface;
        ramp.surfaceColorFooterField = ramp.surfaceInput;
        ramp.barTopRuleWidth = 0;
    } else {
        ramp.surfaceColorFooterField = ramp.surfaceColorFooter;
    }
    // Hover reads as a lift on the dark ramps and as a shade-down on the light
    // ramps, where a lighter hover would wash out against the surface.
    const int hoverDirection = Theme::isLightFamily(family) ? -1 : 1;
    ramp.surfaceHover = Theme::shade(ramp.surface, hoverDirection);
    ramp.surfaceControlHover = ramp.surfaceHover;
    if (accessibility::highContrast()) {
        for (auto* surface : surfaces)
            *surface = Qt::black;
        ramp.surfaceColorFooterField = ramp.surfaceTooltip = Qt::black;
        ramp.surfaceControl = ramp.surfaceControlHover = ramp.surfaceHover = QColor(32, 32, 32);
        ramp.surfaceControlActive = ramp.surfaceControlPressed = QColor(52, 52, 52);
        ramp.content = ramp.contentBody = ramp.contentControl = ramp.contentTooltip = Qt::white;
        ramp.icon = ramp.graphAxis = Qt::white;
        ramp.graphFill = ramp.contentDisabled = QColor(195, 195, 195);
        ramp.borderHeader = ramp.borderTab = ramp.borderColumn = ramp.borderSubtle = Qt::white;
        ramp.borderControl = ramp.borderInput = ramp.borderOptionsBar = ramp.border = Qt::white;
        ramp.borderDisabled = ramp.contentDisabled;
        ramp.selection = ramp.layerSelected = QColor(0, 64, 144);
        ramp.contentLayerSelected = ramp.contentOnSelection = Qt::white;
        ramp.borderControlHover = ramp.accent = Qt::yellow;
        ramp.contentLink = Qt::cyan;
        ramp.tabBorderWidth = ramp.inputBorderWidth = 1;
    }
    return ramp;
}

} // namespace pictura
