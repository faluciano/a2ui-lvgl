#!/usr/bin/env python3
# Copyright 2026 The a2ui-lvgl Authors
# SPDX-License-Identifier: Apache-2.0
"""Draws every upstream basic catalog example on the screens ESP32 boards use.

Each example in third_party/a2ui/catalogs/basic/v1/examples is drawn by
tools/render_sample (the real adapter on a host LVGL display, at the
screen's size in pixels, accepting components that arrive after the ones
that name them) and framed as that screen, at 1:1 scale, so the pictures
compare sizes honestly. Wide screens hold two or three surfaces side by
side, as an app would lay them out.

The pictures are the ones the examples link to: downloaded once into
build/gallery-cache and inlined as data: URLs, which the adapter's
DataUrlImageLoader decodes. Video and audio stay as URLs; without a media
player they show their poster or description above disabled controls.

    uv run --with pillow tools/gallery.py           # build/gallery/, to look at
    uv run --with pillow tools/gallery.py --docs    # docs/gallery/, docs/gallery.md, docs/images/cards/ (README)

Needs `make lvgl` first (build/host/render_sample) and the network for the
first run. The photos are the ones upstream's examples link to (Unsplash,
free to use under the Unsplash License).
"""
import argparse
import base64
import hashlib
import io
import json
import pathlib
import re
import subprocess
import sys
import urllib.request

from PIL import Image, ImageChops, ImageDraw

ROOT = pathlib.Path(__file__).resolve().parent.parent
EXAMPLES = ROOT / "third_party/a2ui/catalogs/basic/v1/examples"
RENDER = ROOT / "build/host/render_sample"
CACHE = ROOT / "build/gallery-cache"
WORK = ROOT / "build/gallery-json"

# The screens, smallest first: size, what it is, the examples shown on it.
# A screen entry is one example, or a tuple of examples side by side.
SCREENS = [
    {
        "size": (240, 320),
        "title": '2.4" to 2.8" SPI displays',
        "about": "ILI9341 and ST7789 panels on an ESP32, ESP32-C3 or ESP32-S3, portrait: "
                 "the smallest screen the library targets.",
        "show": ["contact-card", "restaurant-card", "product-card", "account-balance", "credit-card",
                 "flight-status", "step-counter", "notification-permission", "countdown-timer", "stats-card",
                 "child-list-template", "markdown-text", "modal", "scaffold-simple-text", "scaffold-row-layout"],
    },
    {
        "size": (320, 480),
        "title": '3.5" displays',
        "about": "ST7796 and ILI9488 panels, portrait, often with touch.",
        "show": ["podcast-episode", "sports-player", "track-list", "user-profile", "chat-message",
                 "purchase-complete", "weather-current", "workout-summary", "task-card", "shipping-status",
                 "event-detail", "calendar-day", "login-form", "scaffold-simple-login-form"],
    },
    {
        "size": (480, 480),
        "title": '4" square displays',
        "about": "480 x 480 RGB panels on ESP32-S3 boards, here with the dark theme.",
        "dark": True,
        "show": ["recipe-card", "live-invitation-builder", "coffee-order", "email-compose",
                 "advanced-form-validator", "software-purchase", "scaffold-formatted-text",
                 "scaffold-interactive-button"],
    },
    {
        "size": (800, 480),
        "title": '4.3" to 7" RGB displays',
        "about": "800 x 480 panels on ESP32-S3 boards: one wide surface, or two side by side.",
        "show": [("financial-data-grid",), ("restaurant-card", "track-list"),
                 ("scaffold-complex-layout", "incremental-dashboard")],
    },
    {
        "size": (1024, 600),
        "title": '7" MIPI-DSI displays',
        "about": "1024 x 600, as on the ESP32-P4 board the library is tested on: three surfaces side by side.",
        "show": [("music-player", "movie-card", "scaffold-incremental"),
                 ("podcast-episode", "recipe-card", "product-card")],
    },
]
# The README's pictures: single cards, as wide as a 240 x 320 screen, cut to their height.
README_CARDS = [("restaurant-card", False), ("product-card", False), ("sports-player", False), ("track-list", True)]

BEZEL = 10
GAP = 8  # between surfaces on a wide screen


def fetch(url):
    """The picture at `url` as a baseline JPEG (TJpgDec reads no progressive JPEG)."""
    CACHE.mkdir(parents=True, exist_ok=True)
    path = CACHE / (hashlib.sha1(url.encode()).hexdigest()[:16] + ".jpg")
    if not path.exists():
        req = urllib.request.Request(url, headers={"User-Agent": "a2ui-lvgl-gallery"})
        raw = urllib.request.urlopen(req, timeout=30).read()
        out = io.BytesIO()
        Image.open(io.BytesIO(raw)).convert("RGB").save(out, "JPEG", quality=85)
        path.write_bytes(out.getvalue())
    return "data:image/jpeg;base64," + base64.b64encode(path.read_bytes()).decode()


def inline_pictures(text):
    for url in sorted(set(re.findall(r'"(https://images\.unsplash\.com/[^"]+)"', text))):
        text = text.replace(f'"{url}"', f'"{fetch(url)}"')
    return text


def render(name, w, h, dark):
    """One surface drawn by the adapter at w x h."""
    WORK.mkdir(parents=True, exist_ok=True)
    doc = WORK / f"{name}.json"
    if not doc.exists():
        doc.write_text(inline_pictures((EXAMPLES / f"{name}.json").read_text()))
    png = WORK / f"{name}-{w}x{h}{'-dark' if dark else ''}.png"
    args = [str(RENDER), str(doc), str(png), "--size", f"{w}x{h}", "--progressive"] + (["--dark"] if dark else [])
    subprocess.run(args, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    return Image.open(png).convert("RGB")


def screen(names, size, dark):
    """The surfaces side by side on one screen, framed like the device."""
    if isinstance(names, str):
        names = (names,)
    w, h = size
    col = (w - GAP * (len(names) - 1)) // len(names) if len(names) > 1 else w
    shot = None
    x = 0
    for n in names:
        im = render(n, col, h, dark)
        if shot is None:
            shot = Image.new("RGB", (w, h), im.getpixel((col - 1, h - 1)))  # the screen's background
        shot.paste(im, (x, 0))
        x += col + GAP
    framed = Image.new("RGB", (w + 2 * BEZEL, h + 2 * BEZEL), (255, 255, 255))
    d = ImageDraw.Draw(framed)
    d.rounded_rectangle([0, 0, framed.width - 1, framed.height - 1], radius=BEZEL + 6, fill=(34, 36, 40))
    framed.paste(shot, (BEZEL, BEZEL))
    return framed


def card(name, width, dark):
    """One surface cut to its height (the screen's background below it removed)."""
    im = render(name, width, 1000, dark)
    bg = Image.new("RGB", im.size, im.getpixel((im.width - 1, im.height - 1)))
    box = ImageChops.difference(im, bg).getbbox()
    return im.crop((0, 0, im.width, min(im.height, box[3] + 6))) if box else im


def slug(names):
    return "+".join((names,) if isinstance(names, str) else names)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--docs", action="store_true", help="write docs/gallery/, docs/gallery.md and the README's cards")
    args = ap.parse_args()
    if not RENDER.exists():
        sys.exit("build/host/render_sample is missing: run `make lvgl` first")
    shown = {n for s in SCREENS for e in s["show"] for n in ((e,) if isinstance(e, str) else e)}
    missing = sorted(p.stem for p in EXAMPLES.glob("*.json") if p.stem not in shown)
    if missing:
        print("not on any screen:", ", ".join(missing))
    out_dir = ROOT / ("docs/gallery" if args.docs else "build/gallery")
    out_dir.mkdir(parents=True, exist_ok=True)
    for old in out_dir.glob("*.png"):
        old.unlink()

    lines = [
        "# Gallery",
        "",
        "Every example of the upstream A2UI basic catalog",
        "(`third_party/a2ui/catalogs/basic/v1/examples`), drawn by a2ui-lvgl on the",
        "screen sizes ESP32 boards use. Each picture is the whole screen at 1:1",
        "scale, rendered by the adapter on a host LVGL display with the built-in",
        "Montserrat fonts; a device with the same resolution draws the same pixels.",
        "Pictures are the ones the examples link to, inlined as `data:` URLs and",
        "decoded by `DataUrlImageLoader`. Video and AudioPlayer have no",
        "`MediaPlayer` here, so they show their poster or description above",
        "disabled controls; [`examples/media_surface`](../examples/media_surface)",
        "plays them on a board.",
        "",
        "Regenerate with `make lvgl && uv run --with pillow tools/gallery.py --docs`.",
        "",
    ]
    for s in SCREENS:
        w, h = s["size"]
        dark = s.get("dark", False)
        lines += [f"## {w} x {h}: {s['title']}", "", s["about"], ""]
        for entry in s["show"]:
            name = f"{w}x{h}-{slug(entry)}.png"
            screen(entry, s["size"], dark).save(out_dir / name, optimize=True)
            titles = [json.loads((EXAMPLES / f"{n}.json").read_text()).get("name", n)
                      for n in ((entry,) if isinstance(entry, str) else entry)]
            sources = ", ".join(f"[`{n}`](../third_party/a2ui/catalogs/basic/v1/examples/{n}.json)"
                                for n in ((entry,) if isinstance(entry, str) else entry))
            lines += [f"![{' and '.join(titles)} on a {w} x {h} screen](gallery/{name})", "", sources, ""]
            print(f"drew {name}")
    cards_dir = ROOT / "docs/images/cards" if args.docs else out_dir
    cards_dir.mkdir(parents=True, exist_ok=True)
    for name, dark in README_CARDS:
        card(name, 240, dark).save(cards_dir / f"{name}{'-dark' if dark else ''}.png", optimize=True)
    if args.docs:
        (ROOT / "docs/gallery.md").write_text("\n".join(lines))
        print("wrote docs/gallery.md and docs/images/cards/")


if __name__ == "__main__":
    main()
