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


def deepen(match):
    alpha = float(match[2])
    if alpha == 0 or alpha >= 1:
        return match[0]
    # Lift fine linework more than the translucent washes within closed paths.
    weight = 0.22 if match[1] == "stop-opacity" else 0.36
    return f'{match[1]}="{alpha + weight * (1 - alpha):.3f}"'


# QSvgRenderer ignores nested clip paths. Use the project's flattened bindings
# for matching catalog studies so a cutout cannot become a solid rectangle.
FLATTENED = {
    "invertadj": "adjustments.invert",
    "color2gray": "adjustments.photo-filter",
    "p_addbitmapmask_16x16": "properties.addMask",
    "toolpenpressureopacity": "options.pressureOpacity",
}


def channels():
    # Keep all three outlines above the translucent washes. The shared centre
    # stays open even when the icon is reduced to the 16 px panel slot.
    circles = [('12', '8.5', '.15'), ('8.4', '14.8', '.35'), ('15.6', '14.8', '.55')]
    lines = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="currentColor">']
    for x, y, opacity in circles:
        lines.append(f'  <circle cx="{x}" cy="{y}" r="5.95" opacity="{opacity}" />')
    lines.append('  <g fill="none" stroke="currentColor" stroke-width="1.65">')
    for x, y, _ in circles:
        lines.append(f'    <circle cx="{x}" cy="{y}" r="5.95" />')
    lines.extend(['  </g>', '</svg>', ''])
    return "\n".join(lines)


def lookup_grid():
    # Separate the nine samples by real gutters. A rim keeps the white end of
    # the ramp visible against all the light surfaces.
    lines = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" stroke="currentColor" stroke-width="1.15">']
    for i, tone in enumerate(["fff", "ddd", "bbb", "999", "888", "666", "444", "333", "111"]):
        x, y = 3.5 + 6.25 * (i % 3), 3.5 + 6.25 * (i // 3)
        lines.append(f'  <rect x="{x}" y="{y}" width="4.5" height="4.5" rx=".3" fill="#{tone}" />')
    return "\n".join([*lines, '</svg>', ''])


def light_master(root, path):
    name = path.stem
    if name in {"channelmixeradj", "pl_channels", "adjustments.channel-mixer", "window.panels.channels"}:
        source = channels()
    elif name in {"colorlookupadj", "adjustments.color-lookup"}:
        source = lookup_grid()
    else:
        original = Path("icons", FLATTENED[name] + ".svg") if name in FLATTENED else path
        source = (root / original).read_text(encoding="utf-8")
        # These gradients and stepped ramps need the full range of tones.
        if name not in {"gradientangle", "p_adjustposterize_32x32", "adjustments.posterize",
                        "adjustments.gradient", "adjustments.gradient-map", "adjustments.pattern",
                        "adjustments.invert", "invertadj", "contentgeneratorcolorpicker"}:
            source = re.sub(r'\b((?:fill-|stroke-|stop-)?opacity)="([.0-9]+)"', deepen, source)
    # The ink token lets Sand and Flamingo retain their warmer foregrounds.
    svg = source.replace("<svg ", '<svg color="#2b2b2b" ', 1)
    if name == "contentgeneratorcolorpicker":
        svg = svg.replace('stroke-width="1" opacity="0.75"', 'stroke-width="2.15"')
    if name == "p_visibility":
        svg = svg.replace('stroke-width="1.2"', 'stroke-width="1.65"')
    if name == "vibranceadj":
        svg = svg.replace('stroke-width=".78"', 'stroke-width="1.65"')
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
