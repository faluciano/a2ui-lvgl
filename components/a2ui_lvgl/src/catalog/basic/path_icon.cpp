// Copyright 2026 The a2ui-lvgl Authors
// SPDX-License-Identifier: Apache-2.0

#include "path_icon.h"

#include "svg_path.h"

// Public in LVGL 9 but declared only in its private headers.
extern "C" void lv_image_cache_drop(const void* src);

namespace a2ui_lvgl {
namespace basic {

namespace {

struct MaskCache {
  struct Entry {
    std::string path;
    int32_t size;
    a2ui::WeakRef<IconMask> mask;
  };
  std::vector<Entry> entries;

  void prune() {
    size_t out = 0;
    for (size_t i = 0; i < entries.size(); ++i) {
      if (!entries[i].mask.expired()) {
        if (out != i) entries[out] = std::move(entries[i]);
        ++out;
      }
    }
    entries.resize(out);
  }
};

const char kMaskCacheKey = 0;

MaskCache& cache_of(Surface& surface) {
  std::shared_ptr<void>& slot = surface.resource(&kMaskCacheKey);
  // The resource slot is a public std::shared_ptr<void>; one per surface.
  if (!slot) slot = std::make_shared<MaskCache>();  // ref-check: allow
  return *static_cast<MaskCache*>(slot.get());
}

}  // namespace

IconMask::~IconMask() {
  // LVGL may cache a decoded image by its source address.
  if (!pixels.empty()) lv_image_cache_drop(&image);
}

a2ui::Ref<IconMask> icon_mask(Surface& surface, std::string_view path, int32_t size) {
  if (path.empty() || size <= 0) return nullptr;
  MaskCache& cache = cache_of(surface);
  for (const auto& e : cache.entries) {
    if (e.size == size && e.path == path) {
      if (auto m = e.mask.lock()) return m;
    }
  }
  auto mask = a2ui::make_ref<IconMask>();
  if (!render_svg_path(path, size, &mask->pixels)) return nullptr;
  mask->size = size;
  lv_image_dsc_t& img = mask->image;
  img.header.magic = LV_IMAGE_HEADER_MAGIC;
  img.header.cf = LV_COLOR_FORMAT_A8;
  img.header.w = static_cast<uint32_t>(size);
  img.header.h = static_cast<uint32_t>(size);
  img.header.stride = static_cast<uint32_t>(size);
  img.data_size = static_cast<uint32_t>(mask->pixels.size());
  img.data = mask->pixels.data();
  cache.prune();
  cache.entries.push_back({std::string(path), size, mask});
  return mask;
}

size_t icon_mask_cache_size(Surface& surface) {
  MaskCache& cache = cache_of(surface);
  cache.prune();
  return cache.entries.size();
}

MaskIcon::~MaskIcon() { release(); }

void MaskIcon::release() {
  if (obj_) lv_obj_remove_event_cb_with_user_data(obj_, &MaskIcon::on_event, this);
  obj_ = nullptr;
}

lv_obj_t* MaskIcon::create(lv_obj_t* parent) {
  obj_ = lv_obj_create(parent);
  lv_obj_remove_style_all(obj_);
  lv_obj_set_clickable(obj_, false);
  lv_obj_set_scrollable(obj_, false);
  lv_obj_set_event_bubble(obj_, true);
  lv_obj_add_event_cb(obj_, &MaskIcon::on_event, LV_EVENT_DRAW_MAIN, this);
  lv_obj_add_event_cb(obj_, &MaskIcon::on_event, LV_EVENT_DELETE, this);
  return obj_;
}

void MaskIcon::set(a2ui::Ref<IconMask> mask) {
  if (mask == mask_) return;
  mask_ = std::move(mask);
  if (!obj_) return;
  const int32_t s = mask_ ? mask_->size : 0;
  lv_obj_set_style_min_width(obj_, 0, 0);
  lv_obj_set_size(obj_, s + lv_obj_get_style_pad_left(obj_, LV_PART_MAIN) + lv_obj_get_style_pad_right(obj_, LV_PART_MAIN),
                  s + lv_obj_get_style_pad_top(obj_, LV_PART_MAIN) + lv_obj_get_style_pad_bottom(obj_, LV_PART_MAIN));
  lv_obj_invalidate(obj_);
}

void MaskIcon::on_event(lv_event_t* e) {
  auto* self = static_cast<MaskIcon*>(lv_event_get_user_data(e));
  if (lv_event_get_code(e) == LV_EVENT_DELETE) {
    self->obj_ = nullptr;
    return;
  }
  if (!self->mask_) return;
  lv_obj_t* obj = lv_event_get_current_target_obj(e);
  lv_draw_image_dsc_t d;
  lv_draw_image_dsc_init(&d);
  d.src = &self->mask_->image;
  d.recolor = lv_obj_get_style_text_color_filtered(obj, LV_PART_MAIN);
  d.recolor_opa = LV_OPA_COVER;
  d.opa = lv_obj_get_style_text_opa(obj, LV_PART_MAIN);
  const lv_opa_t obj_opa = lv_obj_get_style_opa_recursive(obj, LV_PART_MAIN);
  if (obj_opa < LV_OPA_MAX) d.opa = static_cast<lv_opa_t>((static_cast<uint32_t>(d.opa) * obj_opa) >> 8);
  lv_area_t area;
  lv_obj_get_content_coords(obj, &area);
  // Centred in the content box (a button may stretch the object).
  const int32_t s = self->mask_->size;
  area.x1 += (lv_area_get_width(&area) - s) / 2;
  area.y1 += (lv_area_get_height(&area) - s) / 2;
  area.x2 = area.x1 + s - 1;
  area.y2 = area.y1 + s - 1;
  lv_draw_image(lv_event_get_layer(e), &d, &area);
}

}  // namespace basic
}  // namespace a2ui_lvgl
