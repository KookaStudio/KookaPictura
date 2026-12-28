"""Light artwork masters for Sol and for the fitted desktop icon bindings."""
from pathlib import Path
import re

from icon_catalog import APP_MAP, icon_relative_path, load_map

# Keep yellow signals bright with a dark perimeter. Primary RGB swatches, true
# black/white cutouts and the highlight tick retain their semantic colours.
ACCENTS = {
    "#ed6e7c": "#a61638", "#48cbd4": "#006673", "#25969c": "#005c63",
    "#35b3b3": "#007073", "#f25554": "#ac1828", "#e84b46": "#a11818",
    "#c2c2c2": "#363943", "#e0e0e0": "#232630", "#808080": "#575961",
}


def light_paths(manifest):
    return {icon_relative_path(item[field])
            for group, field in (("glyphs", "path"), ("bindings", "asset"))
            for item in manifest[group].values()}


def flat_shade(svg, paint):
    # Only replace the decorative shade. Ramps in Gradient and the
    # adjustment controls encode their function and keep their stops.
    svg = re.sub(r'  <defs>\s*<linearGradient [^>]*id="shade"[^>]*>.*?</linearGradient>\s*</defs>\n',
                 '', svg, flags=re.S)
    return svg.replace('fill="url(#shade)"', f'fill="{paint}"')


def light_faces(name, svg):
    # Fitted bindings have expanded strokes, while catalog masters use SVG
    # strokes. Paint just the common faces, leaving both sets of contours.
    if name in {"noprevkey", "nonextkey"}:
        # Keep unavailable keyframe arrows distinguishable from solid arrows.
        return svg.replace(' opacity=".4"', ' fill-opacity=".18"')
    if name in {"tool.hand", "tool.rotateview", "toolhand", "toolrotateview"}:
        return re.sub(r'fill="currentColor" fill-opacity="0?\.61"', 'fill="#fff"', svg)
    if name in {"tool.pen", "tool.freeformpen", "tool.blur", "toolpen", "toolfreepen", "toolblur"}:
        return flat_shade(svg, "#fff")
    if name in {"tool.zoom", "toolzoom"}:
        return svg.replace('stop-color="currentColor" stop-opacity="0.317"',
                           'stop-color="#fff" stop-opacity=".95"').replace(
                               'stop-opacity="0.073"', 'stop-opacity=".22"')
    if name in {"tool.eraser", "tool.backgrounderaser", "tool.magiceraser",
                "toolerase", "tooleraseback", "toolerasemagic"}:
        svg = re.sub(r'fill="currentColor" fill-opacity="0?\.68"', 'fill="#fff"', svg)
        return re.sub(r'fill-opacity="0?\.5"', 'fill-opacity=".72"', svg)
    if name in {"tool.brush", "tool.historybrush", "tool.arthistorybrush", "tool.mixerbrush",
                "tool.colorreplacement", "toolbrush", "toolhistory", "toolhistoryart",
                "toolwetbrush", "toolcolorrepbrush"}:
        # A bright ferrule separates the handle from the bristles at 1×.
        svg = flat_shade(svg, "currentColor").replace(' opacity="0.82"', '')
        return re.sub(r'(<path d="m9\.3 15\.9[^>]*?)fill="currentColor"', r'\1fill="#fff"', svg)
    if name in {"tool.clonestamp", "tool.patternstamp", "toolstampclone", "toolstamppattern"}:
        svg = svg.replace(' opacity=".93"', '').replace(' opacity=".72"', '')
        return svg.replace('M3.55 15.05h16.9l.93 3.75H2.62Z',
                           'M3.55 15.05h16.9l.93 3.25H2.62Z')
    if name in {"tool.horizontaltype", "tool.verticaltype", "tooltypehoriz", "tooltypevert"}:
        return flat_shade(svg, "currentColor")
    if name in {"tool.rectangle", "tool.roundedrectangle", "tool.ellipse", "tool.polygon",
                "tool.customshape", "toolrect", "toolroundedrect", "toolellipse",
                "toolpolygon", "toolcustomshape"}:
        return flat_shade(svg, "#acacac")
    if name in {"tool.crop", "toolcrop"}:
        return flat_shade(svg, "none")
    if name in {"adjustments.photo-filter", "color2gray"}:
        return svg.replace('fill="currentColor" fill-opacity="0.18"', 'fill="#fff"')
    if name in {"adjustments.curves", "curvesadj"}:
        return svg.replace(' opacity=".65"', '').replace('opacity=".48"', 'opacity=".25"')
    if name == "adjustments.solid-color":
        return svg.replace(' fill-opacity="0.22"', '').replace(' opacity="0.627"', '')
    if name in {"layers.kindShape", "slotvectormask", "window.panels.properties", "pl_properties"}:
        return re.sub(r'(?:fill="currentColor" )?opacity="0?\.2[34]"', 'fill="#fff"', svg)
    if name in {"layers.lockAlpha", "app-layers-lockalpha"}:
        return svg.replace('rx="0.6"', 'rx="0.6" fill="#fff"').replace(' fill-opacity="0.7"', '')
    if name in {"window.panels.history", "pl_history"}:
        return svg.replace(' opacity=".58"', '')
    return svg


# QSvgRenderer ignores nested clip paths. Use the project's flattened bindings
# for matching catalog studies so a cutout cannot become a solid rectangle.
FLATTENED = {
    "invertadj": "adjustments.invert",
    "color2gray": "adjustments.photo-filter",
    "p_addbitmapmask_16x16": "properties.addMask",
    "toolpenpressureopacity": "options.pressureOpacity",
}


def channels():
    # White seams keep the overlapping lobes distinct in the 16 px slot.
    lines = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="currentColor">']
    for x, y, tone in [(12, 8, "#858585"), (8, 15, "#555"), (16, 15, "currentColor")]:
        lines.append(f'  <circle cx="{x}" cy="{y}" r="6" fill="{tone}" stroke="#fff" stroke-width="1.25" />')
    lines.extend(['  <circle cx="12" cy="12.5" r="2" fill="#fff" />', '</svg>', ''])
    return "\n".join(lines)


def lookup_grid():
    # Separate the nine samples by real gutters. A rim keeps the white end of
    # the ramp visible against all the light surfaces.
    lines = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" stroke="currentColor" stroke-width="1.15">']
    for i, tone in enumerate(["fff", "eee", "ddd", "999", "888", "666", "444", "333", "111"]):
        x, y = 3.5 + 6.25 * (i % 3), 3.5 + 6.25 * (i // 3)
        lines.append(f'  <rect x="{x}" y="{y}" width="4.5" height="4.5" rx=".3" fill="#{tone}" />')
    return "\n".join([*lines, '</svg>', ''])


# Use the same Sol contours for the fitted adjustment buttons and the
# catalog. The two dark masters encode their tones in opposite directions.
def vibrance():
    return """<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24">
  <defs>
    <radialGradient id="shade" gradientUnits="userSpaceOnUse" cx="12" cy="10" r="6.5">
      <stop offset="0" stop-color="#fff" />
      <stop offset=".25" stop-color="#fff" />
      <stop offset=".55" stop-color="#bcbcbc" />
      <stop offset=".92" stop-color="currentColor" />
    </radialGradient>
  </defs>
  <path d="M3.25 4.55h17.5L12 21Z" fill="url(#shade)" stroke="currentColor" stroke-width="1.5" stroke-linejoin="round" />
</svg>
"""


def selective_color():
    return """<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24">
  <rect x="3" y="3" width="18" height="18" fill="#fff" stroke="currentColor" stroke-width="1.875" stroke-linejoin="round" />
  <path d="M4 4l7.5 8L4 20Z" fill="currentColor" />
  <path d="M20 4l-7.5 8 7.5 8Z" fill="#777" />
</svg>
"""


def light_master(root, path):
    name = path.stem
    if name in {"channelmixeradj", "pl_channels", "adjustments.channel-mixer", "window.panels.channels"}:
        source = channels()
    elif name in {"colorlookupadj", "adjustments.color-lookup"}:
        source = lookup_grid()
    elif name in {"vibranceadj", "adjustments.vibrance"}:
        source = vibrance()
    elif name in {"p_adjustselectivecolor_32x32", "adjustments.selective-color"}:
        source = selective_color()
    else:
        original = Path("icons", FLATTENED[name] + ".svg") if name in FLATTENED else path
        source = (root / original).read_text(encoding="utf-8")
        source = light_faces(name, source)
    # The ink token lets Sand and Flamingo retain their warmer foregrounds.
    svg = source.replace("<svg ", '<svg color="#2b2b2b" ', 1)
    if name == "contentgeneratorcolorpicker":
        svg = svg.replace('stroke-width="1" opacity="0.75"', 'stroke-width="2.15"')
    if name == "p_visibility":
        svg = svg.replace('stroke-width="1.2"', 'stroke-width="1.65"')
    if name == "p_addsmartfiltermask_16x16":
        svg = svg.replace('<g clip-path="url(#badge-gap)">', '<g>')
        svg = svg.replace('  </g>', '  </g>\n  <rect x="14.45" y="12.95" width="8.15" height="8.15" fill="#fff" />')
    for old, new in ACCENTS.items():
        svg = svg.replace(old, new)
    svg = svg.replace('fill="#f6c726"', 'fill="#ffcc32" stroke="#382706" stroke-width="1.4"')
    if name in {"tool.directselection", "tooldirectselect"}:
        svg = svg.replace('fill="currentColor"',
                          'fill="#fff" stroke="currentColor" stroke-width="1.8" stroke-linejoin="round"')
    if path.name == "tool.pathselection.svg":
        # Separate the black pointer from the dark outline with a paper keyline.
        shape = re.search(r'<path d="([^"]+)"', svg)[1]
        svg = svg.replace('stroke-width="1.77622882"', 'stroke-width="2.55"')
        svg = svg.replace('</g>', f'  <path d="{shape}" fill="none" stroke="#fff" '
                                  'stroke-width=".8" stroke-linejoin="round" />\n  </g>')
    if path.name in {"tab.close.svg", "p_tabclose_r.svg"}:
        # Keep the red centre intact on warmer pressed tabs.
        cross = re.search(r'<path [^>]+/>', svg)[0]
        edge = cross.replace("#dc2a2a", "#71151a").replace('stroke-width="2.85"', 'stroke-width="4.3"')
        svg = svg.replace(cross, edge + "\n  " + cross)
    return svg.encode()


def generate(root, manifest):
    for path in sorted(light_paths(manifest)):
        output = root / "light" / path
        output.parent.mkdir(exist_ok=True, parents=True)
        output.write_bytes(light_master(root, path))


if __name__ == "__main__":
    repo = Path(__file__).resolve().parents[1]
    generate(repo / "assets", load_map(repo / APP_MAP))
