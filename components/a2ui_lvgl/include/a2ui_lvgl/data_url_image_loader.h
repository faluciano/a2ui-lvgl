// Copyright 2026 The a2ui-lvgl Authors
// SPDX-License-Identifier: Apache-2.0
//
// An ImageLoader for data: URLs (RFC 2397), which the basic catalog's media
// URL rules allow and agents use to send small pictures inline.
//
// The payload (base64 or percent-encoded) is decoded with LVGL's image
// decoders once, in full, into pixels the image keeps while it is shown (so
// every `fit` can scale it and redraws never decode again; at most 2048 x
// 2048 pixels):
//
//   PNG          LV_USE_LODEPNG (or LV_USE_LIBPNG)
//   JPEG         LV_USE_TJPGD with LV_USE_FS_MEMFS (baseline JPEG only)
//   LVGL binary  always: an LVGL image binary (the 12-byte lv_image_header_t followed by
//                the pixels, as LVGL's image converter writes with --ofmt BIN)
//
// The format is read from the bytes, not trusted from the media type
// (LVGL cannot decode BMP, GIF or SVG from memory this way). A
// payload no enabled decoder can read fails (the Image keeps its
// placeholder). Other URLs go to `next`, the application's own loader, when
// one is given.

#pragma once

#include <cstddef>
#include <memory>
#include <string>

#include "a2ui_lvgl/image_loader.h"

namespace a2ui_lvgl {

class DataUrlImageLoader : public ImageLoader {
 public:
  /** `next` (not owned, may be null) loads every URL that is not a data: URL. */
  explicit DataUrlImageLoader(ImageLoader* next = nullptr, size_t max_bytes = 512 * 1024)
      : next_(next), max_bytes_(max_bytes) {}

  std::shared_ptr<void> load(const ImageRequest& request, ImageDone done) override;

  /** Decoded payloads larger than this fail. */
  size_t max_bytes() const { return max_bytes_; }

 private:
  ImageLoader* next_;
  size_t max_bytes_;
};

namespace detail {
/** Decodes a data: URL's payload. False for a malformed URL or one larger than `max_bytes`. */
bool decode_data_url(const std::string& url, size_t max_bytes, std::string* media_type, std::string* bytes);
}  // namespace detail

}  // namespace a2ui_lvgl
