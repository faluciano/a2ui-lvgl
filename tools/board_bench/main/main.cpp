// Copyright 2026 The a2ui-lvgl Authors
// SPDX-License-Identifier: Apache-2.0
//
// Board bench for a2ui-lvgl: renders every upstream basic catalog example on
// the board's display, three to a screen, and prints for each
//   BENCH-CARD  parse, process and build times, widgets, heap kept
//   BENCH-PAGE  first frame and full-screen redraw times (with a real panel)
// then the peak stack of the task that did all of it, and screenshots
// (SHOT-BEGIN ... SHOT-END, run-length encoded RGB565 in base64) that
// shots.py turns into PNG files. See ../README.md.

#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "a2ui/basic_catalog.h"
#include "a2ui/catalog.h"
#include "a2ui/json.h"
#include "a2ui/message_processor.h"
#include "a2ui_lvgl/a2ui_lvgl.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_timer.h"
#include "examples.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"
#include "mbedtls/base64.h"
#include "panel.h"
#include "sdkconfig.h"

namespace {

constexpr uint32_t kStackBytes = 64 * 1024;
constexpr int kPerPage = 3;
constexpr int kPad = 12;  // screen padding and gap between columns
constexpr int kRedraws = 20;

lv_display_t* g_disp = nullptr;
bool g_real_panel = false;

// {"version":"1.0", <action>: <body>} as a one-message list.
a2ui::Json message(const char* action, a2ui::Json body) {
  return a2ui::Json::array({a2ui::Json::object({{"version", a2ui::Json("1.0")}, {action, std::move(body)}})});
}

// Time between LVGL's render start and render ready events. With the
// CrowPanel's DSI driver (avoid_tearing) the flush waits for the next
// refresh inside RENDER_READY, so this includes that wait: read it as whole
// refresh periods, not as drawing time.
int64_t g_render_start = 0;
int64_t g_render_total = 0;
void on_render(lv_event_t* e) {
  if (lv_event_get_code(e) == LV_EVENT_RENDER_START) {
    g_render_start = esp_timer_get_time();
  } else {
    g_render_total += esp_timer_get_time() - g_render_start;
  }
}

int64_t now_us() { return esp_timer_get_time(); }
double ms(int64_t us) { return static_cast<double>(us) / 1000.0; }
size_t free_internal() { return heap_caps_get_free_size(MALLOC_CAP_INTERNAL); }
size_t free_psram() { return heap_caps_get_free_size(MALLOC_CAP_SPIRAM); }

uint32_t count_widgets(lv_obj_t* obj) {
  uint32_t n = 1;
  for (uint32_t i = 0; i < lv_obj_get_child_count(obj); ++i) {
    n += count_widgets(lv_obj_get_child(obj, static_cast<int32_t>(i)));
  }
  return n;
}

// Run-length encodes the RGB565 snapshot as (count, pixel) pairs of
// little-endian uint16 and prints it in base64 lines.
void dump_screenshot(const char* name, lv_obj_t* screen) {
  lv_draw_buf_t* snap = lv_snapshot_take(screen, LV_COLOR_FORMAT_RGB565);
  if (snap == nullptr) {
    printf("SHOT-ERROR %s: snapshot failed\n", name);
    return;
  }
  const uint32_t w = snap->header.w, h = snap->header.h, stride = snap->header.stride;
  std::vector<uint16_t> rle;
  rle.reserve(64 * 1024);
  uint16_t run_px = 0, run_n = 0;
  for (uint32_t y = 0; y < h; ++y) {
    const auto* row = reinterpret_cast<const uint16_t*>(snap->data + y * stride);
    for (uint32_t x = 0; x < w; ++x) {
      const uint16_t px = row[x];
      if (run_n != 0 && px == run_px && run_n < 0xFFFF) {
        ++run_n;
      } else {
        if (run_n != 0) {
          rle.push_back(run_n);
          rle.push_back(run_px);
        }
        run_px = px;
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
  constexpr size_t kChunk = 576;  // 768 base64 characters per line
  unsigned char line[800];
  for (size_t off = 0; off < len; off += kChunk) {
    size_t out = 0;
    const size_t n = len - off < kChunk ? len - off : kChunk;
    mbedtls_base64_encode(line, sizeof(line), &out, bytes + off, n);
    line[out] = '\0';
    printf("S:%s\n", line);
  }
  printf("SHOT-END %s\n", name);
  fflush(stdout);
}

struct Bench {
  a2ui::CatalogPtr catalog;
  std::unique_ptr<a2ui::MessageProcessor> processor;
  a2ui_lvgl::Theme light = a2ui_lvgl::Theme::light();
  a2ui_lvgl::Theme dark = a2ui_lvgl::Theme::dark_theme();
};

struct Card {
  std::string surface_id;
  std::unique_ptr<a2ui_lvgl::Surface> view;
};

// One screen of up to three examples. Returns false if any of them failed.
bool run_page(Bench& b, int page, const Example* const* examples, int count, bool dark, bool shot) {
  const a2ui_lvgl::Theme& theme = dark ? b.dark : b.light;
  a2ui_lvgl::apply_lvgl_theme(g_disp, theme);
  lv_obj_t* old = lv_screen_active();
  lv_obj_t* screen = lv_obj_create(nullptr);
  lv_obj_set_style_bg_color(screen, theme.background, 0);
  lv_obj_set_style_pad_all(screen, kPad, 0);
  lv_obj_set_style_pad_column(screen, kPad, 0);
  lv_obj_set_flex_flow(screen, LV_FLEX_FLOW_ROW);
  lv_screen_load(screen);
  lv_obj_delete(old);

  bool ok = true;
  std::vector<Card> cards;
  for (int i = 0; i < count; ++i) {
    const Example& ex = *examples[i];
    const size_t int0 = free_internal(), ps0 = free_psram();

    int64_t t0 = now_us();
    a2ui::Json::ParseResult parsed = a2ui::Json::parse(ex.text);
    int64_t t_parse = now_us() - t0;
    if (!parsed.ok) {
      printf("BENCH-ERROR %s: invalid JSON: %s\n", ex.name, parsed.error.c_str());
      ok = false;
      continue;
    }
    std::vector<std::string> before;
    for (const auto& s : b.processor->model().surfaces()) before.push_back(s.first);

    t0 = now_us();
    a2ui::Status st = b.processor->process_messages(parsed.value["messages"]);
    int64_t t_process = now_us() - t0;
    if (!st.ok()) printf("BENCH-WARN %s: %s\n", ex.name, st.error().message.c_str());

    a2ui::SurfaceModel* model = nullptr;
    std::string id;
    for (const auto& s : b.processor->model().surfaces()) {
      bool is_new = true;
      for (const auto& old_id : before) is_new = is_new && old_id != s.first;
      if (is_new) {
        id = s.first;
        model = s.second.get();
        break;
      }
    }
    if (model == nullptr) {
      printf("BENCH-ERROR %s: no surface\n", ex.name);
      ok = false;
      continue;
    }

    lv_obj_t* column = lv_obj_create(screen);
    lv_obj_remove_style_all(column);
    const int32_t hres = lv_display_get_horizontal_resolution(g_disp);
    lv_obj_set_size(column, (hres - kPad * (kPerPage + 1)) / kPerPage, LV_PCT(100));

    a2ui_lvgl::SurfaceConfig config;
    config.registry = &a2ui_lvgl::basic_registry();
    config.theme = &theme;
    t0 = now_us();
    auto view = std::make_unique<a2ui_lvgl::Surface>(*model, column, config);
    lv_obj_update_layout(screen);
    int64_t t_build = now_us() - t0;

    printf("BENCH-CARD %-28s parse %6.2f ms  process %6.2f ms  build %6.2f ms  widgets %3" PRIu32
           "  heap kept internal %+7ld psram %+8ld  json %u B\n",
           ex.name, ms(t_parse), ms(t_process), ms(t_build), count_widgets(column),
           static_cast<long>(int0) - static_cast<long>(free_internal()),
           static_cast<long>(ps0) - static_cast<long>(free_psram()), static_cast<unsigned>(strlen(ex.text)));
    cards.push_back({id, std::move(view)});
  }

  int64_t t0 = now_us();
  lv_refr_now(g_disp);
  const int64_t t_first = now_us() - t0;

  if (g_real_panel) {
    g_render_total = 0;
    t0 = now_us();
    for (int i = 0; i < kRedraws; ++i) {
      lv_obj_invalidate(screen);
      lv_refr_now(g_disp);
    }
    const int64_t t_redraw = (now_us() - t0) / kRedraws;
    const int64_t t_render = g_render_total / kRedraws;
    printf("BENCH-PAGE %2d %-5s first frame %6.2f ms  full redraw %6.2f ms (%.1f fps; render events %6.2f ms)  widgets %" PRIu32
           "  internal free %u  psram free %u\n",
           page, dark ? "dark" : "light", ms(t_first), ms(t_redraw), 1000.0 / ms(t_redraw), ms(t_render),
           count_widgets(screen), static_cast<unsigned>(free_internal()), static_cast<unsigned>(free_psram()));
  } else {
    // Headless: frame times would only measure drawing into a RAM buffer.
    printf("BENCH-PAGE %2d %-5s widgets %" PRIu32 "  internal free %u  psram free %u\n", page,
           dark ? "dark" : "light", count_widgets(screen), static_cast<unsigned>(free_internal()),
           static_cast<unsigned>(free_psram()));
  }

  // A typical live update: one value in the countdown card's data model
  // changes, the bound Text re-resolves, and LVGL redraws only that area.
  for (const auto& card : cards) {
    if (card.surface_id != "gallery-countdown-timer") continue;
    int64_t t_proc = 0;
    g_render_total = 0;
    t0 = now_us();
    for (int i = 0; i < kRedraws; ++i) {
      char minutes[8];
      std::snprintf(minutes, sizeof(minutes), "%02d", 31 - i);
      a2ui::Json update = message("updateDataModel", a2ui::Json::object({{"surfaceId", a2ui::Json(card.surface_id)},
                                                                         {"path", a2ui::Json("/minutes")},
                                                                         {"value", a2ui::Json(minutes)}}));
      const int64_t p0 = now_us();
      a2ui::Status st = b.processor->process_messages(update);
      t_proc += now_us() - p0;
      if (!st.ok()) printf("BENCH-WARN update: %s\n", st.error().message.c_str());
      lv_refr_now(g_disp);
    }
    const int64_t t_update = (now_us() - t0) / kRedraws;
    if (g_real_panel) {
      printf("BENCH-UPDATE countdown-timer /minutes: process %.2f ms, render events %.2f ms, process and redraw %.2f ms (%.1f fps)\n",
             ms(t_proc / kRedraws), ms(g_render_total / kRedraws), ms(t_update), 1000.0 / ms(t_update));
    } else {
      printf("BENCH-UPDATE countdown-timer /minutes: process %.2f ms\n", ms(t_proc / kRedraws));
    }
  }

  if (shot) {
    char name[96];
    std::snprintf(name, sizeof(name), "page%02d-%s", page, dark ? "dark" : "light");
    for (int i = 0; i < count; ++i) {
      std::strncat(name, "-", sizeof(name) - std::strlen(name) - 1);
      std::strncat(name, examples[i]->name, sizeof(name) - std::strlen(name) - 1);
    }
    dump_screenshot(name, screen);
  }

  // Tear down: views first, then the surfaces, so the next page starts clean.
  for (auto& card : cards) {
    card.view.reset();
    a2ui::Status st = b.processor->process_messages(
        message("deleteSurface", a2ui::Json::object({{"surfaceId", a2ui::Json(card.surface_id)}})));
    if (!st.ok()) printf("BENCH-WARN delete %s: %s\n", card.surface_id.c_str(), st.error().message.c_str());
  }
  return ok;
}

void bench_task(void*) {
  vTaskDelay(pdMS_TO_TICKS(500));
  auto* b = new Bench();
  lvgl_port_lock(0);

  const size_t int0 = free_internal(), ps0 = free_psram();
  int64_t t0 = now_us();
  auto result = a2ui::basic_catalog::load();
  const int64_t t_catalog = now_us() - t0;
  if (!result.ok()) {
    printf("BENCH-ERROR catalog: %s\n", result.error().message.c_str());
    lvgl_port_unlock();
    vTaskDelete(nullptr);
  }
  b->catalog = result.value();
  b->processor = std::make_unique<a2ui::MessageProcessor>(std::vector<a2ui::CatalogPtr>{b->catalog});
  printf("BENCH-CATALOG %s load %.2f ms  heap kept internal %+ld psram %+ld\n",
         a2ui::basic_catalog::compact_by_default() ? "compact" : "Json", ms(t_catalog),
         static_cast<long>(int0) - static_cast<long>(free_internal()),
         static_cast<long>(ps0) - static_cast<long>(free_psram()));

#if CONFIG_BENCH_SCREENSHOTS
  const bool shots = true;
#else
  const bool shots = false;
#endif
  bool ok = true;
  int page = 0;
  for (size_t i = 0; i < kExampleCount; i += kPerPage, ++page) {
    const Example* group[kPerPage];
    int n = 0;
    for (size_t j = i; j < kExampleCount && n < kPerPage; ++j) group[n++] = &kExamples[j];
    ok = run_page(*b, page, group, n, false, shots) && ok;
  }
  // The dark theme on the first pages, for comparison.
  for (int p = 0; p < 2; ++p, ++page) {
    const Example* group[kPerPage] = {&kExamples[p * 3], &kExamples[p * 3 + 1], &kExamples[p * 3 + 2]};
    ok = run_page(*b, page, group, kPerPage, true, shots) && ok;
  }

  printf("BENCH-STACK bench task used %" PRIu32 " of %" PRIu32 " bytes across all %u examples\n",
         kStackBytes - static_cast<uint32_t>(uxTaskGetStackHighWaterMark(nullptr)), kStackBytes,
         static_cast<unsigned>(kExampleCount));
  printf("BENCH-HEAP internal free %u, lowest ever %u; psram free %u\n", static_cast<unsigned>(free_internal()),
         static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)),
         static_cast<unsigned>(free_psram()));
  printf("BENCH-DONE %s\n", ok ? "ok" : "failed");
  fflush(stdout);
  lvgl_port_unlock();
  vTaskDelete(nullptr);
}

}  // namespace

extern "C" void app_main(void) {
  printf("BENCH-START %s, %u examples, internal free %u, psram free %u\n", CONFIG_IDF_TARGET,
         static_cast<unsigned>(kExampleCount), static_cast<unsigned>(free_internal()),
         static_cast<unsigned>(free_psram()));
  g_disp = bench_panel_init();
  if (g_disp == nullptr) {
    printf("BENCH-ERROR panel init failed\n");
    return;
  }
  g_real_panel = bench_panel_is_real();
  lvgl_port_lock(0);
  lv_display_add_event_cb(g_disp, on_render, LV_EVENT_RENDER_START, nullptr);
  lv_display_add_event_cb(g_disp, on_render, LV_EVENT_RENDER_READY, nullptr);
  lvgl_port_unlock();
  xTaskCreate(bench_task, "bench", kStackBytes, nullptr, 4, nullptr);
}
