// Copyright 2026 The a2ui-lvgl Authors
// SPDX-License-Identifier: Apache-2.0

#include "a2ui_lvgl/data_url_image_loader.h"

#include <cctype>
#include <cstring>
#include <string>

// lv_image_decoder_dsc_t's fields are private to LVGL 9; include only that
// header, not the whole lvgl_private.h, which pulls in driver headers such as
// SDL's that an application may not have on its include path.
#include "src/image/lv_image_decoder_private.h"

namespace a2ui_lvgl {

namespace {

int base64_value(unsigned char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '+' || c == '-') return 62;  // base64 and base64url
  if (c == '/' || c == '_') return 63;
  return -1;
}

int hex_value(unsigned char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

bool decode_base64(const char* s, size_t n, size_t max_bytes, std::string* out) {
  out->clear();
  out->reserve(n / 4 * 3);
  uint32_t acc = 0;
  int bits = 0;
  bool padding = false;
  for (size_t i = 0; i < n; ++i) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    if (std::isspace(c)) continue;
    if (c == '=') {
      padding = true;
      continue;
    }
    // Percent-encoded padding ("%3D") from URL-escaping agents.
    if (c == '%' && i + 2 < n && s[i + 1] == '3' && (s[i + 2] == 'D' || s[i + 2] == 'd')) {
      padding = true;
      i += 2;
      continue;
    }
    const int v = base64_value(c);
    if (v < 0 || padding) return false;
    acc = (acc << 6) | static_cast<uint32_t>(v);
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      out->push_back(static_cast<char>((acc >> bits) & 0xFF));
      if (out->size() > max_bytes) return false;
    }
  }
  return true;
}

bool decode_percent(const char* s, size_t n, size_t max_bytes, std::string* out) {
  out->clear();
  for (size_t i = 0; i < n; ++i) {
    if (s[i] == '%') {
      if (i + 2 >= n) return false;
      const int hi = hex_value(static_cast<unsigned char>(s[i + 1]));
      const int lo = hex_value(static_cast<unsigned char>(s[i + 2]));
      if (hi < 0 || lo < 0) return false;
      out->push_back(static_cast<char>(hi * 16 + lo));
      i += 2;
    } else {
      out->push_back(s[i]);
    }
    if (out->size() > max_bytes) return false;
  }
  return true;
}

bool starts_with_ci(const std::string& s, size_t at, const char* prefix) {
  const size_t n = std::strlen(prefix);
  if (s.size() < at + n) return false;
  for (size_t i = 0; i < n; ++i) {
    if (std::tolower(static_cast<unsigned char>(s[at + i])) != prefix[i]) return false;
  }
  return true;
}

/** A payload, then the image decoded from it once, in full. */
struct Decoded {
  std::string bytes;
  lv_image_dsc_t image{};    // Points into `bytes`, then into `pixels`.
  lv_draw_buf_t* pixels = nullptr;
  ~Decoded() {
    if (image.data) lv_image_cache_drop(&image);
    if (pixels) lv_draw_buf_destroy(pixels);
  }
};

/** Decoded images larger than this many pixels fail (a 2048 x 2048 ARGB8888 image is 16 MB). */
constexpr uint64_t kMaxPixels = 2048ull * 2048ull;

/**
 * Decodes `d->image` (a PNG or JPEG) once, in full, and points it at plain
 * pixels. LVGL's JPEG decoder hands out strips, which LVGL cannot scale, so
 * without this only `fit: none` would draw; and without an image cache
 * every redraw would decode again.
 */
bool decode_in_full(Decoded* d) {
  lv_image_decoder_args_t args;
  std::memset(&args, 0, sizeof(args));
  args.no_cache = true;
  lv_image_decoder_dsc_t dsc;
  std::memset(&dsc, 0, sizeof(dsc));
  if (lv_image_decoder_open(&dsc, &d->image, &args) != LV_RESULT_OK) return false;
  const uint32_t w = dsc.header.w, h = dsc.header.h;
  bool ok = w > 0 && h > 0 && static_cast<uint64_t>(w) * h <= kMaxPixels;
  lv_draw_buf_t* out = nullptr;
  if (ok && dsc.decoded) {
    out = lv_draw_buf_dup(dsc.decoded);
    ok = out != nullptr;
  } else if (ok) {
    lv_area_t full = {0, 0, static_cast<int32_t>(w) - 1, static_cast<int32_t>(h) - 1};
    lv_area_t part = {LV_COORD_MIN, LV_COORD_MIN, LV_COORD_MIN, LV_COORD_MIN};
    bool any = false;
    while (ok && lv_image_decoder_get_area(&dsc, &full, &part) == LV_RESULT_OK) {
      const lv_draw_buf_t* strip = dsc.decoded;
      if (!strip) break;
      const lv_color_format_t cf = static_cast<lv_color_format_t>(strip->header.cf);
      if (!out) {
        out = lv_draw_buf_create(w, h, cf, LV_STRIDE_AUTO);
        if (!out) {
          ok = false;
          break;
        }
      }
      const uint32_t px = lv_color_format_get_size(cf);
      if (cf != out->header.cf || part.x1 < 0 || part.y1 < 0 || part.x2 >= static_cast<int32_t>(w) ||
          part.y2 >= static_cast<int32_t>(h)) {
        ok = false;
        break;
      }
      const size_t row = static_cast<size_t>(part.x2 - part.x1 + 1) * px;
      for (int32_t y = part.y1; y <= part.y2; ++y) {
        std::memcpy(out->data + static_cast<size_t>(y) * out->header.stride + static_cast<size_t>(part.x1) * px,
                    strip->data + static_cast<size_t>(y - part.y1) * strip->header.stride, row);
      }
      any = true;
      if (part.y2 >= static_cast<int32_t>(h) - 1 && part.x2 >= static_cast<int32_t>(w) - 1) break;  // Done.
    }
    ok = ok && any;
  }
  lv_image_decoder_close(&dsc);
  if (!ok) {
    if (out) lv_draw_buf_destroy(out);
    return false;
  }
  d->pixels = out;
  lv_draw_buf_to_image(out, &d->image);
  // The encoded bytes are no longer needed.
  std::string().swap(d->bytes);
  return true;
}

/** A JPEG's size from its first start-of-frame marker. */
bool jpeg_size(const uint8_t* p, size_t n, uint32_t* w, uint32_t* h) {
  size_t i = 2;
  while (i + 4 <= n) {
    if (p[i] != 0xFF) return false;
    const uint8_t marker = p[i + 1];
    if (marker == 0xFF) {  // Fill byte.
      ++i;
      continue;
    }
    if (marker == 0xD8 || (marker >= 0xD0 && marker <= 0xD7) || marker == 0x01) {
      i += 2;
      continue;
    }
    const size_t len = (static_cast<size_t>(p[i + 2]) << 8) | p[i + 3];
    if (len < 2 || i + 2 + len > n) return false;
    const bool sof = marker >= 0xC0 && marker <= 0xCF && marker != 0xC4 && marker != 0xC8 && marker != 0xCC;
    if (sof) {
      if (len < 7) return false;
      *h = (static_cast<uint32_t>(p[i + 5]) << 8) | p[i + 6];
      *w = (static_cast<uint32_t>(p[i + 7]) << 8) | p[i + 8];
      return *w > 0 && *h > 0;
    }
    i += 2 + len;
  }
  return false;
}

/** Points `d->image` at the payload. False when no format matches. */
bool describe_payload(Decoded* d) {
  const auto* p = reinterpret_cast<const uint8_t*>(d->bytes.data());
  const size_t n = d->bytes.size();
  lv_image_dsc_t& img = d->image;
  img.header.magic = LV_IMAGE_HEADER_MAGIC;
  static const uint8_t kPng[] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
  const bool png = n >= 24 && std::memcmp(p, kPng, sizeof(kPng)) == 0;
  const bool jpeg = n >= 4 && p[0] == 0xFF && p[1] == 0xD8 && p[2] == 0xFF;
  if (png || jpeg) {
    // LVGL's PNG decoder reads the size from the bytes; its JPEG decoder
    // takes it from the descriptor.
    img.header.cf = LV_COLOR_FORMAT_RAW;
    if (jpeg) {
      uint32_t w = 0, h = 0;
      if (!jpeg_size(p, n, &w, &h)) return false;
      img.header.w = w;
      img.header.h = h;
    }
    img.data = p;
    img.data_size = static_cast<uint32_t>(n);
    return true;
  }
  // An LVGL image binary: lv_image_header_t, then the pixels.
  if (n > sizeof(lv_image_header_t) && p[0] == LV_IMAGE_HEADER_MAGIC) {
    lv_image_header_t h;
    std::memcpy(&h, p, sizeof(h));
    if (h.w == 0 || h.h == 0) return false;
    const uint32_t bpp = lv_color_format_get_bpp(static_cast<lv_color_format_t>(h.cf));
    if (bpp == 0) return false;
    uint32_t stride = h.stride ? h.stride : (h.w * bpp + 7) / 8;
    if (stride < (h.w * bpp + 7) / 8) return false;
    const size_t body = n - sizeof(lv_image_header_t);
    if (static_cast<uint64_t>(stride) * h.h > body) return false;
    img.header = h;
    img.header.stride = stride;
    img.data = p + sizeof(lv_image_header_t);
    img.data_size = static_cast<uint32_t>(body);
    return true;
  }
  return false;
}

}  // namespace

namespace detail {

bool decode_data_url(const std::string& url, size_t max_bytes, std::string* media_type, std::string* bytes) {
  size_t b = 0;
  while (b < url.size() && static_cast<unsigned char>(url[b]) <= 0x20) ++b;
  if (!starts_with_ci(url, b, "data:")) return false;
  const size_t comma = url.find(',', b + 5);
  if (comma == std::string::npos) return false;
  const std::string meta = url.substr(b + 5, comma - b - 5);
  bool base64 = false;
  media_type->clear();
  size_t start = 0;
  bool first = true;
  while (start <= meta.size()) {
    size_t semi = meta.find(';', start);
    if (semi == std::string::npos) semi = meta.size();
    std::string part = meta.substr(start, semi - start);
    for (auto& c : part) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (first) {
      *media_type = part;
    } else if (part == "base64") {
      base64 = true;
    }
    first = false;
    start = semi + 1;
  }
  size_t e = url.size();
  while (e > comma + 1 && static_cast<unsigned char>(url[e - 1]) <= 0x20) --e;
  const char* payload = url.data() + comma + 1;
  const size_t len = e - comma - 1;
  return base64 ? decode_base64(payload, len, max_bytes, bytes) : decode_percent(payload, len, max_bytes, bytes);
}

}  // namespace detail

std::shared_ptr<void> DataUrlImageLoader::load(const ImageRequest& request, ImageDone done) {
  size_t b = 0;
  while (b < request.url.size() && static_cast<unsigned char>(request.url[b]) <= 0x20) ++b;
  if (!starts_with_ci(request.url, b, "data:")) {
    if (next_) return next_->load(request, std::move(done));
    done(nullptr);
    return nullptr;
  }
  // The handle type is ImageLoader's public std::shared_ptr<void>.
  auto decoded = std::make_shared<Decoded>();  // ref-check: allow
  std::string media_type;
  if (!detail::decode_data_url(request.url, max_bytes_, &media_type, &decoded->bytes) ||
      !describe_payload(decoded.get())) {
    done(nullptr);
    return nullptr;
  }
  // PNG and JPEG are decoded now, so an unreadable payload fails here
  // (the Image shows its failed mark) and drawing never decodes again.
  if (decoded->image.header.cf == LV_COLOR_FORMAT_RAW && !decode_in_full(decoded.get())) {
    done(nullptr);
    return nullptr;
  }
  done(&decoded->image);
  return decoded;
}

}  // namespace a2ui_lvgl
