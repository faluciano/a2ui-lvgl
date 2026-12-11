// Copyright 2026 The a2ui-lvgl Authors
// SPDX-License-Identifier: Apache-2.0
//
// Icons drawn from SVG path data: Icon (catalog names and svgPath names) and
// the media components' buttons and placeholders.
//
// A path is filled once per surface and size into an A8 mask (svg_path.h)
// and shared by every icon showing it, so a list of fifty stars keeps one
// 576-byte mask. MaskIcon is a plain LVGL object that draws its mask tinted
// with the inherited text colour.

#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "a2ui/ref.h"
#include "a2ui_lvgl/surface.h"
#include "lvgl.h"

namespace a2ui_lvgl {
namespace basic {

/** A filled path at one size, as an LVGL A8 image. */
struct IconMask {
  IconMask() = default;
  ~IconMask();
  IconMask(const IconMask&) = delete;
  IconMask& operator=(const IconMask&) = delete;

  std::vector<uint8_t> pixels;
  lv_image_dsc_t image{};
  int32_t size = 0;
};

/**
 * The mask of `path` at `size` pixels, shared through the surface's cache.
 * Null when the path has nothing to draw.
 */
a2ui::Ref<IconMask> icon_mask(Surface& surface, std::string_view path, int32_t size);

/** The masks alive in a surface's cache (for tests). */
size_t icon_mask_cache_size(Surface& surface);

/**
 * An object drawing an IconMask in the inherited text colour. The object
 * belongs to the LVGL tree; deleting it from outside is safe.
 */
class MaskIcon {
 public:
  MaskIcon() = default;
  ~MaskIcon();
  MaskIcon(const MaskIcon&) = delete;
  MaskIcon& operator=(const MaskIcon&) = delete;

  /** Creates the (unstyled, non-clickable) object under `parent`. */
  lv_obj_t* create(lv_obj_t* parent);
  /** Shows `mask` (null draws nothing) and sizes the object to it plus its padding. */
  void set(a2ui::Ref<IconMask> mask);
  const a2ui::Ref<IconMask>& mask() const { return mask_; }
  lv_obj_t* obj() const { return obj_; }
  /** Detaches from the object (which stays in the tree) and forgets it. */
  void release();

 private:
  static void on_event(lv_event_t* e);
  lv_obj_t* obj_ = nullptr;
  a2ui::Ref<IconMask> mask_;
};

}  // namespace basic
}  // namespace a2ui_lvgl
