// Copyright 2026 The a2ui-lvgl Authors
// SPDX-License-Identifier: Apache-2.0
//
// Media surface example: three A2UI surfaces side by side on the board's
// display (main/media_demo.json, from make_demo.py): a Video with a poster,
// the upstream podcast-episode example with its AudioPlayer, and the
// upstream recipe-card example. Their photos are data: URLs decoded on the
// device by DataUrlImageLoader. A demo MediaPlayer (demo_player.h) plays the
// Video and the AudioPlayer with test frames, so the whole playback path
// runs without a decoder.
//
// The console shows what it costs and, with screenshots on, two pictures
// (SHOT-BEGIN ... SHOT-END, read by tools/board_bench/shots.py): the surfaces
// as built, and while playing. Then playback loops so the panel keeps moving.

#include <cinttypes>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "a2ui/basic_catalog.h"
#include "a2ui/message_processor.h"
#include "a2ui_lvgl/a2ui_lvgl.h"
#include "demo_player.h"
#include "esp_heap_caps.h"
#include "esp_lvgl_port.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"
#include "mbedtls/base64.h"
#include "panel.h"
#include "sdkconfig.h"

extern const char media_demo_json[] asm("_binary_media_demo_json_start");

namespace {

constexpr uint32_t kStackBytes = 32 * 1024;
constexpr const char* kSurfaces[] = {"trailer", "gallery-podcast-episode", "gallery-recipe-card"};
constexpr int kGap = 8;

/** A player view: the surface it is in and its component id. */
struct Player {
  int surface;
  const char* id;
};
constexpr Player kPlayers[] = {{0, "video"}, {1, "audio_player"}};

size_t free_internal() { return heap_caps_get_free_size(MALLOC_CAP_INTERNAL); }
size_t free_psram() { return heap_caps_get_free_size(MALLOC_CAP_SPIRAM); }
double ms_since(int64_t t0) { return static_cast<double>(esp_timer_get_time() - t0) / 1000.0; }

// Run-length encoded RGB565 in base64 lines, as tools/board_bench prints them.
void dump_screenshot(const char* name, lv_obj_t* screen) {
  lv_draw_buf_t* snap = lv_snapshot_take(screen, LV_COLOR_FORMAT_RGB565);
  if (snap == nullptr) {
    printf("SHOT-ERROR %s: snapshot failed\n", name);
    return;
  }
  const uint32_t w = snap->header.w, h = snap->header.h, stride = snap->header.stride;
  std::vector<uint16_t> rle;
  uint16_t run_px = 0, run_n = 0;
  for (uint32_t y = 0; y < h; ++y) {
    const auto* row = reinterpret_cast<const uint16_t*>(snap->data + y * stride);
    for (uint32_t x = 0; x < w; ++x) {
      if (run_n != 0 && row[x] == run_px && run_n < 0xFFFF) {
        ++run_n;
      } else {
        if (run_n != 0) {
          rle.push_back(run_n);
          rle.push_back(run_px);
        }
        run_px = row[x];
        run_n = 1;
      }
    }
  }
  rle.push_back(run_n);
  rle.push_back(run_px);
  lv_draw_buf_destroy(snap);
  const auto* bytes = reinterpret_cast<const unsigned char*>(rle.data());
  const size_t len = rle.size() * sizeof(uint16_t);
  printf("SHOT-BEGIN %s %" PRIu32 " %" PRIu32 " %u\n", name, w, h, static_cast<unsigned>(len));
  unsigned char line[800];
  for (size_t off = 0; off < len; off += 576) {
    size_t out = 0;
    mbedtls_base64_encode(line, sizeof(line), &out, bytes + off, len - off < 576 ? len - off : 576);
    line[out] = '\0';
    printf("S:%s\n", line);
  }
  printf("SHOT-END %s\n", name);
  fflush(stdout);
}

/** Holds the LVGL port lock for a scope. */
struct Locked {
  Locked() { lvgl_port_lock(0); }
  ~Locked() { lvgl_port_unlock(); }
};

void wait_ms(uint32_t ms) { vTaskDelay(pdMS_TO_TICKS(ms)); }

void media_task(void*) {
  wait_ms(300);
  static a2ui_lvgl::DataUrlImageLoader image_loader;
  static DemoMediaPlayer media_player;
  static a2ui_lvgl::Theme theme = a2ui_lvgl::Theme::light();
  std::unique_ptr<a2ui::MessageProcessor> processor;
  std::vector<std::unique_ptr<a2ui_lvgl::Surface>> views;
  auto player = [&views](const Player& p) { return views[p.surface]->find_view(p.id); };
  {
    Locked lock;
    const size_t int0 = free_internal(), ps0 = free_psram();
    auto catalog = a2ui::basic_catalog::load();
    if (!catalog.ok()) {
      printf("MEDIA-ERROR catalog: %s\n", catalog.error().message.c_str());
      vTaskDelete(nullptr);
    }
    processor = std::make_unique<a2ui::MessageProcessor>(std::vector<a2ui::CatalogPtr>{catalog.value()});
    int64_t t0 = esp_timer_get_time();
    const a2ui::Status st = processor->process_text(media_demo_json);
    const double t_process = ms_since(t0);
    if (!st.ok()) printf("MEDIA-ERROR messages: %s\n", st.error().message.c_str());

    lv_obj_t* screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, theme.background, 0);
    a2ui_lvgl::apply_lvgl_theme(lv_display_get_default(), theme);
    // Three columns, one surface each, as an app would lay out several cards.
    lv_obj_t* row = lv_obj_create(screen);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, lv_pct(100), lv_pct(100));
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(row, kGap, 0);
    a2ui_lvgl::SurfaceConfig config;
    config.registry = &a2ui_lvgl::basic_registry();
    config.theme = &theme;
    config.services.image_loader = &image_loader;
    config.services.media_player = &media_player;
    t0 = esp_timer_get_time();
    for (const char* id : kSurfaces) {
      a2ui::SurfaceModel* model = processor->model().get_surface(id);
      if (!model) {
        printf("MEDIA-ERROR no surface %s\n", id);
        vTaskDelete(nullptr);
      }
      lv_obj_t* column = lv_obj_create(row);
      lv_obj_remove_style_all(column);
      lv_obj_set_height(column, lv_pct(100));
      lv_obj_set_flex_grow(column, 1);
      views.push_back(std::make_unique<a2ui_lvgl::Surface>(*model, column, config));
    }
    const double t_build = ms_since(t0);
    t0 = esp_timer_get_time();
    lv_refr_now(nullptr);
    const double t_frame = ms_since(t0);
    printf("MEDIA-BUILD process %.1f ms, build 3 surfaces (decodes 3 photos) %.1f ms, first frame %.1f ms\n",
           t_process, t_build, t_frame);
    printf("MEDIA-HEAP kept internal %+ld, psram %+ld\n", static_cast<long>(int0) - static_cast<long>(free_internal()),
           static_cast<long>(ps0) - static_cast<long>(free_psram()));
    for (const Player& p : {Player{1, "artwork"}, Player{2, "recipe_image"}}) {
      a2ui_lvgl::NodeView* v = player(p);
      printf("MEDIA-IMAGE %-12s %s\n", p.id, v ? v->describe()["state"].as_string().c_str() : "missing");
    }
    for (const Player& p : kPlayers) {
      a2ui_lvgl::NodeView* v = player(p);
      a2ui::Json d = v ? v->describe() : a2ui::Json();
      printf("MEDIA-PLAYER %-12s %s %s\n", p.id, d["status"].as_string().c_str(), d["time"].as_string().c_str());
    }
#if CONFIG_MEDIA_SCREENSHOTS
    dump_screenshot("media-1-ready", screen);
#endif
    // Press play on both, as a tap would.
    for (const Player& p : kPlayers) {
      if (a2ui_lvgl::NodeView* v = player(p)) v->simulate_gesture();
    }
  }
  wait_ms(4000);
  {
    Locked lock;
    for (const Player& p : kPlayers) {
      a2ui_lvgl::NodeView* v = player(p);
      a2ui::Json d = v ? v->describe() : a2ui::Json();
      printf("MEDIA-PLAYER %-12s %s %s\n", p.id, d["status"].as_string().c_str(), d["time"].as_string().c_str());
    }
#if CONFIG_MEDIA_SCREENSHOTS
    dump_screenshot("media-2-playing", lv_screen_active());
#endif
    printf("MEDIA-STACK media task used %" PRIu32 " of %" PRIu32 " bytes\n",
           kStackBytes - static_cast<uint32_t>(uxTaskGetStackHighWaterMark(nullptr)), kStackBytes);
    printf("MEDIA-HEAP internal free %u, lowest ever %u; psram free %u\n", static_cast<unsigned>(free_internal()),
           static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)),
           static_cast<unsigned>(free_psram()));
    printf("MEDIA-DONE\n");
    fflush(stdout);
  }
  // Keep the panel moving: start again whenever a player has ended.
  for (;;) {
    wait_ms(1000);
    Locked lock;
    for (const Player& p : kPlayers) {
      a2ui_lvgl::NodeView* v = player(p);
      if (v && v->describe()["status"].as_string() == "ended") v->simulate_gesture();
    }
  }
}

}  // namespace

extern "C" void app_main(void) {
  printf("MEDIA-START %s, internal free %u, psram free %u\n", CONFIG_IDF_TARGET, static_cast<unsigned>(free_internal()),
         static_cast<unsigned>(free_psram()));
  if (bench_panel_init() == nullptr) {
    printf("MEDIA-ERROR panel init failed\n");
    return;
  }
  xTaskCreate(media_task, "media", kStackBytes, nullptr, 4, nullptr);
}
