#!/usr/bin/env python3
# Copyright 2026 The a2ui-lvgl Authors
# SPDX-License-Identifier: Apache-2.0
"""Draws the test pictures and writes everything made from them.

Each picture has one job, listed in test/images/README.md:

  fit-chart.png        320 x 160. Four coloured quadrants and a centred circle,
                       so every Image `fit` reads at a glance in a fixed box:
                       the circle turns oval under `fill`, bands appear
                       under `contain`, the edges go under `cover`.
  fit-chart-20x10.png  The same chart, small enough for the pixel test to
                       predict every pixel of each fit.
  poster-16x9.jpg      The chart at 16:9 as a baseline JPEG: the Video poster
                       (cover in a 16:9 frame shows all of it) and the JPEG
                       path of the data: URL loader.
  avatar.png           64 x 64 head and shoulders for the avatar and icon
                       variants.
  pixels-4x2.png       Two rows of known colours, checked pixel by pixel after
  pixels-4x2.bmp       decoding (the BMP must be refused: LVGL has no
  pixels-16x8.jpg      in-memory BMP decoder). The JPEG is two flat 8 x 8
                       blocks so its colours survive compression.

Written from them:

  test/images/*                          the pictures
  test/lvgl/test_images.h                the small ones as data: URLs
  test/lvgl/renders/media-images.json    adapter render fixtures
  test/lvgl/renders/media-players.json

Needs Pillow:  uv run --with pillow tools/gen_test_images.py
"""
import base64
import io
import json
import pathlib

from PIL import Image, ImageDraw

ROOT = pathlib.Path(__file__).resolve().parent.parent
IMAGES = ROOT / "test/images"
BASIC = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json"

# The chart's colours, also named in test_images.h for the pixel test.
CHART = {
    "top_left": (220, 50, 50),  # red
    "top_right": (40, 160, 80),  # green
    "bottom_left": (40, 90, 200),  # blue
    "bottom_right": (240, 190, 40),  # yellow
    "circle": (255, 255, 255),
}
# pixels-4x2: top row red green blue white, bottom row black yellow cyan magenta.
PIXELS = [
    [(255, 0, 0), (0, 255, 0), (0, 0, 255), (255, 255, 255)],
    [(0, 0, 0), (255, 255, 0), (0, 255, 255), (255, 0, 255)],
]
JPEG_HALVES = [(255, 0, 0), (0, 0, 255)]  # pixels-16x8.jpg: left red, right blue


def fit_chart(w, h, outline=True):
    im = Image.new("RGB", (w, h))
    d = ImageDraw.Draw(im)
    mx, my = w // 2, h // 2
    d.rectangle([0, 0, mx - 1, my - 1], fill=CHART["top_left"])
    d.rectangle([mx, 0, w - 1, my - 1], fill=CHART["top_right"])
    d.rectangle([0, my, mx - 1, h - 1], fill=CHART["bottom_left"])
    d.rectangle([mx, my, w - 1, h - 1], fill=CHART["bottom_right"])
    r = h * 0.3
    d.ellipse([mx - r, my - r, mx + r - 1, my + r - 1], fill=CHART["circle"],
              outline=(30, 30, 30) if outline else None, width=max(1, h // 48))
    return im


def avatar(n):
    im = Image.new("RGB", (n, n), (70, 110, 200))
    d = ImageDraw.Draw(im)
    skin = (250, 220, 190)
    d.ellipse([n * 0.31, n * 0.16, n * 0.69, n * 0.53], fill=skin)
    d.ellipse([n * 0.12, n * 0.6, n * 0.88, n * 1.25], fill=skin)
    return im


def pixels():
    im = Image.new("RGB", (4, 2))
    for y, row in enumerate(PIXELS):
        for x, c in enumerate(row):
            im.putpixel((x, y), c)
    return im


def jpeg_halves():
    im = Image.new("RGB", (16, 8))
    d = ImageDraw.Draw(im)
    d.rectangle([0, 0, 7, 7], fill=JPEG_HALVES[0])
    d.rectangle([8, 0, 15, 7], fill=JPEG_HALVES[1])
    return im


def save(im, name, **opts):
    path = IMAGES / name
    fmt = {"png": "PNG", "jpg": "JPEG", "bmp": "BMP"}[path.suffix[1:]]
    im.save(path, fmt, **opts)
    return path


def data_url(path):
    mime = {".png": "image/png", ".jpg": "image/jpeg", ".bmp": "image/bmp"}[path.suffix]
    return f"data:{mime};base64," + base64.b64encode(path.read_bytes()).decode()


def write_json(path, value, compact=False):
    text = json.dumps(value, separators=(",", ":")) if compact else json.dumps(value, indent=1)
    path.write_text(text + "\n")
    print(f"wrote {path.relative_to(ROOT)} ({path.stat().st_size} bytes)")


def surface(surface_id, name, description, components):
    return {
        "name": name,
        "description": description,
        "messages": [
            {"version": "1.0", "createSurface": {"surfaceId": surface_id, "catalogId": BASIC}},
            {"version": "1.0", "updateComponents": {"surfaceId": surface_id, "components": components}},
        ],
    }


def caption(cid, text):
    return {"id": cid, "component": "Text", "text": text, "variant": "caption"}


def fit_row(prefix, url, fits):
    """A labelled header Image (a fixed 200 px high box) for each fit, as equal columns."""
    out = []
    for f in fits:
        out += [
            {"id": f"{prefix}{f}", "component": "Column", "weight": 1, "align": "center",
             "children": [f"i_{f}", f"l_{f}"]},
            {"id": f"i_{f}", "component": "Image", "url": url, "variant": "header", "fit": f},
            caption(f"l_{f}", f),
        ]
    return out


def main():
    IMAGES.mkdir(exist_ok=True)
    chart = save(fit_chart(320, 160), "fit-chart.png", optimize=True)
    chart_small = save(fit_chart(20, 10, outline=False), "fit-chart-20x10.png", optimize=True)
    poster = save(fit_chart(320, 180), "poster-16x9.jpg", quality=85)
    face = save(avatar(64), "avatar.png", optimize=True)
    px_png = save(pixels(), "pixels-4x2.png")
    px_bmp = save(pixels(), "pixels-4x2.bmp")
    px_jpg = save(jpeg_halves(), "pixels-16x8.jpg", quality=95, subsampling=0)
    for p in sorted(IMAGES.glob("*.*")):
        if p.suffix != ".md":
            print(f"wrote {p.relative_to(ROOT)} ({p.stat().st_size} bytes)")

    # The pixel and loader tests' pictures, with the colours they check.
    def rgb(c):
        return "{" + ", ".join(str(v) for v in c) + "}"

    lines = [
        "// Generated by tools/gen_test_images.py from test/images/. Do not edit.",
        "#pragma once",
        "",
        "#include <cstdint>",
        "",
        "namespace test_images {",
        "",
        "struct Rgb {",
        "  uint8_t r, g, b;",
        "};",
        "",
        "// fit-chart-20x10.png: quadrants and a white circle of radius 3 at the centre.",
        f"constexpr const char* kFitChart20x10 = \"{data_url(chart_small)}\";",
    ]
    lines += [f"constexpr Rgb kChart{''.join(w.title() for w in k.split('_'))} = {rgb(v)};" for k, v in CHART.items()]
    lines += [
        "",
        "// pixels-4x2: top row red green blue white, bottom row black yellow cyan magenta.",
        f"constexpr const char* kPixels4x2Png = \"{data_url(px_png)}\";",
        f"constexpr const char* kPixels4x2Bmp = \"{data_url(px_bmp)}\";",
        "constexpr Rgb kPixels4x2[2][4] = {"
        + ", ".join("{" + ", ".join(rgb(c) for c in row) + "}" for row in PIXELS) + "};",
        "",
        "// pixels-16x8.jpg: left 8 x 8 red, right 8 x 8 blue.",
        f"constexpr const char* kPixels16x8Jpeg = \"{data_url(px_jpg)}\";",
        f"constexpr Rgb kJpegLeft = {rgb(JPEG_HALVES[0])};",
        f"constexpr Rgb kJpegRight = {rgb(JPEG_HALVES[1])};",
        "",
        "}  // namespace test_images",
    ]
    header = ROOT / "test/lvgl/test_images.h"
    header.write_text("\n".join(lines) + "\n")
    print(f"wrote {header.relative_to(ROOT)}")

    chart_url, poster_url, face_url = data_url(chart), data_url(poster), data_url(face)
    fits = ["fill", "contain", "cover", "none", "scaleDown"]

    write_json(ROOT / "test/lvgl/renders/media-images.json", surface(
        "media-images", "Image fit and variants",
        "Adapter render fixture, written by tools/gen_test_images.py: each Image fit of the fit chart "
        "(test/images/fit-chart.png) in a fixed box, the size of each variant, and the failed mark.",
        [
            {"id": "root", "component": "Column", "children": ["t1", "fits", "fits2", "t2", "vars", "t3", "states"]},
            caption("t1", "fit: the 320 x 160 fit chart in a fixed box (header variant, 200 px high)"),
            {"id": "fits", "component": "Row", "children": ["c_fill", "c_contain", "c_cover"]},
            {"id": "fits2", "component": "Row", "children": ["c_none", "c_scaleDown", "c_gap"]},
            *fit_row("c_", chart_url, fits),
            {"id": "c_gap", "component": "Column", "weight": 1, "children": []},
            caption("t2", "variant: icon, avatar (avatar.png), smallFeature (fit chart, at most 100 px wide)"),
            {"id": "vars", "component": "Row", "align": "center", "children": ["ic", "av", "sm"]},
            {"id": "ic", "component": "Image", "url": face_url, "variant": "icon"},
            {"id": "av", "component": "Image", "url": face_url, "variant": "avatar", "fit": "cover"},
            {"id": "sm", "component": "Image", "url": chart_url, "variant": "smallFeature"},
            caption("t3", "failed: an https URL with no loader for it, and an undecodable data: URL"),
            {"id": "states", "component": "Row", "children": ["s1", "s2"]},
            {"id": "s1", "component": "Image", "url": "https://example.com/photo.jpg", "variant": "smallFeature"},
            {"id": "s2", "component": "Image", "url": "data:image/png;base64,AAAA", "variant": "smallFeature"},
        ]))

    write_json(ROOT / "test/lvgl/renders/media-players.json", surface(
        "media-players", "Video and AudioPlayer",
        "Adapter render fixture, written by tools/gen_test_images.py: Video (poster-16x9.jpg, placeholder) "
        "and AudioPlayer as drawn without a MediaPlayer: picture or description above disabled controls.",
        [
            {"id": "root", "component": "Column", "children": ["h1", "v1", "h2", "v2", "h3", "a1"]},
            caption("h1", "Video with a poster"),
            {"id": "v1", "component": "Video", "url": "https://example.com/trailer.mp4", "posterUrl": poster_url},
            caption("h2", "Video without a poster"),
            {"id": "v2", "component": "Video", "url": "https://example.com/clip.mp4"},
            caption("h3", "AudioPlayer"),
            {"id": "a1", "component": "AudioPlayer", "url": "https://example.com/episode.mp3",
             "description": "Episode 12: Building for small screens"},
        ]))


if __name__ == "__main__":
    main()
