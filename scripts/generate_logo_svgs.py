#!/usr/bin/env python3
# ######################################################################
#
# BeeBEEP
#
# Peer-to-peer (P2P) secure messenger for mobile and desktop platforms.
#
# Copyright (C) 2010-2026 Marco Mastroddi
# SPDX-License-Identifier: GPL-3.0-only
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License version 3 as
# published by the Free Software Foundation.
#
# This program is distributed in the hope that it will be useful, but
# WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
# General Public License for more details. You should have received a
# copy of it along with this program (LICENSE); if not, see
# <https://www.gnu.org/licenses/>.
#
# Author: Marco Mastroddi <https://www.marcomastroddi.com>
#
# ######################################################################
"""
Generates the five logo SVGs in assets/icons/ from the one hand-made
source, assets/icons/source/beebeep-logo.svg:

  beebeep.svg            rich, as drawn
  beebeep-dark.svg       rich, antennae outlined light for a dark ground
  beebeep-flat.svg       flat colors, no gloss
  beebeep-flat-dark.svg  flat, antennae outlined light
  beebeep-mono.svg       one tint, details cut out, layers split by gaps

  ./scripts/generate_logo_svgs.py

Then run scripts/generate_asset_app_icon.sh for the platform icons.

**Why generated, not hand-kept**: QtSvg draws a <g clip-path> unclipped,
so the source's clipped stripes and gloss are baked here into plain
polygons already intersected with their clip shape (Sutherland-Hodgman
against the flattened clip ellipse, which is convex). The source may use
<ellipse>, <circle> and <path> (M/L/C/Z, absolute) with rotate/translate/
scale transforms -- what the logo needs, nothing more. Every output is
recentered in its 512x512 box with a small margin.
"""

import copy
import math
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

SVG_NS = "http://www.w3.org/2000/svg"
XLINK_HREF = "{http://www.w3.org/1999/xlink}href"  # not plain href: Inkscape 1.2 ignores that inside a mask
ET.register_namespace("", SVG_NS)
ET.register_namespace("xlink", "http://www.w3.org/1999/xlink")

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "assets" / "icons" / "source" / "beebeep-logo.svg"
OUT_DIR = ROOT / "assets" / "icons"

MARGIN = 14            # px of the 512 box left free on the longest side
CURVE_STEPS = 48       # segments per cubic Bezier when flattening
ELLIPSE_STEPS = 240    # vertices of a flattened ellipse
MONO_GAP = 5           # user units of separation between one-tint layers

# Flat colors per source gradient: honey amber (not yellow), warm brown stripes, the theme's neutrals.
FLAT_FILLS = {
    "headGrad": "#F2B23A",
    "bodyGrad": "#E29A1C",
    "stripeGrad": "#6E4219",
    "eyeGrad": "#14202B",
    "wingBackGrad": "#BFD3DE",
    "wingFrontGrad": "#DCE8EF",
    "wingBubbleGrad": "#C9DAE3",
    "antennaGrad": "#14202B",
}
# The dark-ground variants keep the antennae black, as drawn, and give them
# this light outline so they don't vanish on navy (the splash).
DARK_GROUND_OUTLINE = {"stroke": "#C9DAE3", "stroke-width": "2.2", "stroke-linejoin": "round"}


def tag(element):
    return element.tag.split("}", 1)[-1]


def q(name):
    return f"{{{SVG_NS}}}{name}"


# ---------------------------------------------------------------- geometry

def matrix_multiply(a, b):
    return (a[0] * b[0] + a[2] * b[1], a[1] * b[0] + a[3] * b[1],
            a[0] * b[2] + a[2] * b[3], a[1] * b[2] + a[3] * b[3],
            a[0] * b[4] + a[2] * b[5] + a[4], a[1] * b[4] + a[3] * b[5] + a[5])


def parse_transform(text):
    matrix = (1, 0, 0, 1, 0, 0)
    for name, args in re.findall(r"(\w+)\s*\(([^)]*)\)", text or ""):
        values = [float(v) for v in re.split(r"[\s,]+", args.strip()) if v]
        if name == "translate":
            step = (1, 0, 0, 1, values[0], values[1] if len(values) > 1 else 0)
        elif name == "scale":
            sy = values[1] if len(values) > 1 else values[0]
            step = (values[0], 0, 0, sy, 0, 0)
        elif name == "rotate":
            angle = math.radians(values[0])
            c, s = math.cos(angle), math.sin(angle)
            step = (c, s, -s, c, 0, 0)
            if len(values) == 3:
                cx, cy = values[1], values[2]
                step = matrix_multiply(matrix_multiply((1, 0, 0, 1, cx, cy), step), (1, 0, 0, 1, -cx, -cy))
        else:
            sys.exit(f"unsupported transform: {name}")
        matrix = matrix_multiply(matrix, step)
    return matrix


def apply(matrix, point):
    x, y = point
    return (matrix[0] * x + matrix[2] * y + matrix[4], matrix[1] * x + matrix[3] * y + matrix[5])


def cubic(p0, p1, p2, p3, steps):
    points = []
    for i in range(1, steps + 1):
        t = i / steps
        u = 1 - t
        points.append((u ** 3 * p0[0] + 3 * u * u * t * p1[0] + 3 * u * t * t * p2[0] + t ** 3 * p3[0],
                       u ** 3 * p0[1] + 3 * u * u * t * p1[1] + 3 * u * t * t * p2[1] + t ** 3 * p3[1]))
    return points


def path_polygon(d):
    tokens = re.findall(r"[MLCZmlcz]|-?\d*\.?\d+(?:e-?\d+)?", d)
    points, current, command, i = [], (0.0, 0.0), None, 0

    def number():
        nonlocal i
        value = float(tokens[i])
        i += 1
        return value

    while i < len(tokens):
        if re.fullmatch(r"[A-Za-z]", tokens[i]):
            command = tokens[i]
            i += 1
            if command in "Zz":
                continue
        if command == "M":
            current = (number(), number())
            points.append(current)
            command = "L"
        elif command == "L":
            current = (number(), number())
            points.append(current)
        elif command == "C":
            p1, p2, p3 = (number(), number()), (number(), number()), (number(), number())
            points.extend(cubic(current, p1, p2, p3, CURVE_STEPS))
            current = p3
        else:
            sys.exit(f"unsupported path command {command!r} in {d!r} (absolute M/L/C/Z only)")
    return points


def shape_polygon(element):
    kind = tag(element)
    if kind in ("ellipse", "circle"):
        cx, cy = float(element.get("cx", 0)), float(element.get("cy", 0))
        rx = float(element.get("r" if kind == "circle" else "rx"))
        ry = float(element.get("r" if kind == "circle" else "ry"))
        points = [(cx + rx * math.cos(2 * math.pi * k / ELLIPSE_STEPS), cy + ry * math.sin(2 * math.pi * k / ELLIPSE_STEPS))
                  for k in range(ELLIPSE_STEPS)]
    elif kind == "path":
        points = path_polygon(element.get("d"))
    else:
        sys.exit(f"unsupported shape <{kind}>")
    matrix = parse_transform(element.get("transform"))
    return [apply(matrix, p) for p in points]


def signed_area(polygon):
    return sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(polygon, polygon[1:] + polygon[:1])) / 2


def clip_polygon(subject, clip):
    """Sutherland-Hodgman: subject (any simple polygon) clipped by a convex clip polygon."""
    if signed_area(clip) < 0:
        clip = clip[::-1]
    output = subject
    for a, b in zip(clip, clip[1:] + clip[:1]):
        def inside(p):
            return (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0]) >= 0

        def crossing(p, r):
            dx1, dy1 = r[0] - p[0], r[1] - p[1]
            dx2, dy2 = b[0] - a[0], b[1] - a[1]
            denominator = dx1 * dy2 - dy1 * dx2
            t = ((a[0] - p[0]) * dy2 - (a[1] - p[1]) * dx2) / denominator
            return (p[0] + t * dx1, p[1] + t * dy1)

        source, output = output, []
        if not source:
            break
        previous = source[-1]
        for point in source:
            if inside(point):
                if not inside(previous):
                    output.append(crossing(previous, point))
                output.append(point)
            elif inside(previous):
                output.append(crossing(previous, point))
            previous = point
    return output


def polygon_d(polygon):
    return "M " + " L ".join(f"{x:.2f} {y:.2f}" for x, y in polygon) + " Z"


# ---------------------------------------------------------------- source

class Shape:
    """One drawable element of the source's artwork group, in the group's own coordinates."""

    def __init__(self, element, clip=None):
        self.element = element
        self.clip = clip  # the clip polygon it is drawn inside, or None

    @property
    def fill(self):
        return self.element.get("fill", "")

    def gradient(self):
        match = re.fullmatch(r"url\(#(\w+)\)", self.fill)
        return match.group(1) if match else None

    def polygon(self):
        polygon = shape_polygon(self.element)
        return clip_polygon(polygon, self.clip) if self.clip else polygon


def load_source():
    tree = ET.parse(SOURCE)
    root = tree.getroot()
    defs = root.find(q("defs"))
    clips = {c.get("id"): shape_polygon(list(c)[0]) for c in defs.findall(q("clipPath"))}
    artwork = next(g for g in root.findall(q("g")))

    shapes = []
    for child in artwork:
        if tag(child) == "g" and child.get("clip-path"):
            clip = clips[re.fullmatch(r"url\(#(\w+)\)", child.get("clip-path")).group(1)]
            shapes.extend(Shape(grandchild, clip) for grandchild in child)
        elif tag(child) in ("ellipse", "circle", "path"):
            shapes.append(Shape(child))
    return root, defs, artwork, shapes


def centering_transform(artwork, polygons):
    matrix = parse_transform(artwork.get("transform"))
    points = [apply(matrix, p) for polygon in polygons for p in polygon]
    min_x, max_x = min(p[0] for p in points), max(p[0] for p in points)
    min_y, max_y = min(p[1] for p in points), max(p[1] for p in points)
    scale = (512 - 2 * MARGIN) / max(max_x - min_x, max_y - min_y)
    center_x, center_y = (min_x + max_x) / 2, (min_y + max_y) / 2
    return f"translate(256 256) scale({scale:.4f}) translate({-center_x:.2f} {-center_y:.2f})"


def svg_root(comment):
    root = ET.Element(q("svg"), {"viewBox": "0 0 512 512"})
    root.append(ET.Comment(f" BeeBEEP logo, {comment} Generated by scripts/generate_logo_svgs.py from assets/icons/source/beebeep-logo.svg. "))
    return root


def write(root, name):
    ET.indent(root, space="  ")
    (OUT_DIR / name).write_text(ET.tostring(root, encoding="unicode") + "\n")
    print(f"wrote assets/icons/{name}")


def placed(artwork, centering):
    outer = ET.Element(q("g"), {"transform": centering})
    inner = ET.SubElement(outer, q("g"), {"transform": artwork.get("transform", "")})
    return outer, inner


# ---------------------------------------------------------------- outputs

def rich(source_defs, artwork, shapes, centering, dark):
    root = svg_root("rich version" + (", antennae outlined light for a dark ground." if dark else "."))
    defs = copy.deepcopy(source_defs)
    for clip in defs.findall(q("clipPath")):
        defs.remove(clip)
    root.append(defs)

    outer, inner = placed(artwork, centering)
    for shape in shapes:
        if shape.clip:
            element = ET.SubElement(inner, q("path"), {k: v for k, v in shape.element.attrib.items() if k not in ("d", "cx", "cy", "rx", "ry", "r", "transform")})
            element.set("d", polygon_d(shape.polygon()))
        else:
            element = copy.deepcopy(shape.element)
            if dark and shape.gradient() == "antennaGrad":
                for attribute, value in DARK_GROUND_OUTLINE.items():
                    element.set(attribute, value)
            inner.append(element)
    root.append(outer)
    return root


def flat_shapes(shapes):
    """The flat rendering's shapes: gradients become solid colors, gloss and outline-only strokes go, the eye's white catch-lights stay."""
    kept = []
    for shape in shapes:
        gradient = shape.gradient()
        if gradient in FLAT_FILLS:
            kept.append((shape, FLAT_FILLS[gradient]))
        elif shape.fill.upper() == "#FFFFFF" and tag(shape.element) == "circle":
            kept.append((shape, "#FFFFFF"))
    return kept


def flat(artwork, shapes, centering, dark):
    root = svg_root("flat version" + (", antennae outlined light for a dark ground." if dark else ": platform app icons, window and tray icon."))
    outer, inner = placed(artwork, centering)
    for shape, color in flat_shapes(shapes):
        if shape.clip:
            element = ET.SubElement(inner, q("path"), {"d": polygon_d(shape.polygon())})
        else:
            element = ET.SubElement(inner, shape.element.tag, {k: v for k, v in shape.element.attrib.items()
                                                                if k not in ("fill", "stroke", "stroke-width", "opacity")})
        element.set("fill", color)
        if dark and shape.gradient() == "antennaGrad":
            for attribute, value in DARK_GROUND_OUTLINE.items():
                element.set(attribute, value)
        if color == "#FFFFFF" and shape.element.get("opacity"):
            element.set("opacity", shape.element.get("opacity"))
    root.append(outer)
    return root


def mono(artwork, shapes, centering):
    """One tint: every shape black, each separated from the ones under it by a MONO_GAP cut; the eye's white catch-lights are plain holes.

    **Stripes are drawn, not cut out**: they cover most of the body, so
    holes would leave the body barely there -- a gap around each stripe
    keeps it readable instead. Each outline is defined once and reused
    through <use>, so the masks don't repeat every polygon.
    """
    root = svg_root("one-tint version: Android themed icon and any single-color slot.")
    defs = ET.SubElement(root, q("defs"))
    outer, inner = placed(artwork, centering)

    layers = flat_shapes(shapes)
    for index, (shape, _color) in enumerate(layers):
        ET.SubElement(defs, q("path"), {"id": f"s{index}", "d": polygon_d(shape.polygon())})

    for index, (shape, color) in enumerate(layers):
        if color == "#FFFFFF":
            continue
        mask_id = f"cut{index}"
        mask = ET.SubElement(defs, q("mask"), {"id": mask_id, "maskUnits": "userSpaceOnUse", "x": "-400", "y": "-400", "width": "1400", "height": "1400"})
        ET.SubElement(mask, q("rect"), {"x": "-400", "y": "-400", "width": "1400", "height": "1400", "fill": "#FFFFFF"})
        for later in range(index + 1, len(layers)):
            hole = ET.SubElement(mask, q("use"), {XLINK_HREF: f"#s{later}", "fill": "#000000"})
            if layers[later][1] != "#FFFFFF":
                hole.set("stroke", "#000000")
                hole.set("stroke-width", str(2 * MONO_GAP))
                hole.set("stroke-linejoin", "round")
        ET.SubElement(inner, q("use"), {XLINK_HREF: f"#s{index}", "fill": "#000000", "mask": f"url(#{mask_id})"})
    root.append(outer)
    return root


def main():
    if not SOURCE.exists():
        sys.exit(f"source not found: {SOURCE}")
    _, source_defs, artwork, shapes = load_source()
    centering = centering_transform(artwork, [s.polygon() for s in shapes])

    write(rich(source_defs, artwork, shapes, centering, dark=False), "beebeep.svg")
    write(rich(source_defs, artwork, shapes, centering, dark=True), "beebeep-dark.svg")
    write(flat(artwork, shapes, centering, dark=False), "beebeep-flat.svg")
    write(flat(artwork, shapes, centering, dark=True), "beebeep-flat-dark.svg")
    write(mono(artwork, shapes, centering), "beebeep-mono.svg")


if __name__ == "__main__":
    main()
