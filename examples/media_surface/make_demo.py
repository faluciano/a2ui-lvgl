#!/usr/bin/env python3
# Copyright 2026 The a2ui-lvgl Authors
# SPDX-License-Identifier: Apache-2.0
"""Writes main/media_demo.json, the three surfaces the example draws.

  trailer                  a Video of the trailer the upstream movie-card
                           example links to, with that card's poster
  gallery-podcast-episode  upstream podcast-episode example (AudioPlayer)
  gallery-recipe-card      upstream recipe-card example (Image, Tabs)

The upstream messages are used as they are, with the photos they link to
inlined as data: URLs (fetched by tools/gallery.py), so the example needs
no network. Needs Pillow and the network:

    uv run --with pillow examples/media_surface/make_demo.py
"""
import json
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import gallery  # noqa: E402  (fetch(), inline_pictures())

EXAMPLES = ROOT / "third_party/a2ui/catalogs/basic/v1/examples"
BASIC = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json"


def upstream(name):
    return json.loads(gallery.inline_pictures((EXAMPLES / f"{name}.json").read_text()))["messages"]


def trailer():
    movie = next(m["updateDataModel"]["value"] for m in upstream("movie-card") if "updateDataModel" in m)
    return [
        {"version": "1.0", "createSurface": {"surfaceId": "trailer", "catalogId": BASIC}},
        {"version": "1.0", "updateComponents": {"surfaceId": "trailer", "components": [
            {"id": "root", "component": "Card", "child": "column"},
            {"id": "column", "component": "Column", "children": ["title_row", "video", "genre"]},
            {"id": "title_row", "component": "Row", "children": ["title", "year"], "align": "center"},
            {"id": "title", "component": "Text", "text": {"@path": "/title"}},
            {"id": "year", "component": "Text", "text": {"@path": "/year"}, "variant": "caption"},
            {"id": "video", "component": "Video", "url": {"@path": "/trailerUrl"}, "posterUrl": {"@path": "/poster"}},
            {"id": "genre", "component": "Text", "text": {"@path": "/genre"}, "variant": "caption"},
        ]}},
        {"version": "1.0", "updateDataModel": {"surfaceId": "trailer", "path": "/", "value": movie}},
    ]


def main():
    messages = trailer() + upstream("podcast-episode") + upstream("recipe-card")
    out = HERE / "main/media_demo.json"
    out.write_text(json.dumps(messages, separators=(",", ":"), ensure_ascii=False) + "\n")
    print(f"wrote {out.relative_to(ROOT)} ({out.stat().st_size} bytes)")


if __name__ == "__main__":
    main()
