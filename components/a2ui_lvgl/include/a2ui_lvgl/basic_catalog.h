// Copyright 2026 The a2ui-lvgl Authors
// SPDX-License-Identifier: Apache-2.0
//
// LVGL implementations of the A2UI v1.0 basic catalog components
// (catalogs/basic/v1, basic_catalog_implementation_guide.md).
//
// Decoupled from the surface and dispatcher: an application can start from
// basic_registry(), copy it, and replace any entry (ComponentRegistry::add)
// with its own design-system widget.
//
// Microcontroller notes:
//   - Video and AudioPlayer draw their frame or description and playback
//     controls; the playback itself comes from SurfaceConfig::services.
//     media_player (media_player.h). Without one the controls are disabled
//     and a Video shows its poster.
//   - Image pixels come from SurfaceConfig::services.image_loader; without
//     one, a placeholder box sized by the variant is shown. DataUrlImageLoader
//     (data_url_image_loader.h) decodes data: URLs.
//   - Icon draws the catalog's names from Material icon path data, and
//     `svgPath` names from their own path, as tinted alpha masks.
//   - Text renders a Markdown subset (markdown.h).

#pragma once

#include "a2ui_lvgl/component.h"

namespace a2ui_lvgl {

/** Adds the basic catalog implementations (catalog-agnostic entries) to `registry`. */
void register_basic_components(ComponentRegistry& registry);

/** A process-wide registry holding the basic catalog implementations. */
const ComponentRegistry& basic_registry();

/** The SVG path data (24 x 24 view box) Icon draws for a basic catalog icon name; null for other names. */
const char* basic_icon_path(const std::string& name);

/**
 * An LV_SYMBOL_* glyph (or a short ASCII stand-in) for a basic catalog icon
 * name. Icon draws path data instead; to show these glyphs, set
 * `services.icon_glyph = a2ui_lvgl::basic_icon_glyph`.
 */
const char* basic_icon_glyph(const std::string& name);

}  // namespace a2ui_lvgl
