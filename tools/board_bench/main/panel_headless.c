/* Copyright 2026 The a2ui-lvgl Authors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Headless display: LVGL renders into a RAM buffer and the flush drops the
 * pixels, so the bench runs on any board. Screenshots still work (they come
 * from lv_snapshot, not from the panel); frame times are not printed.
 */
#include "panel.h"

#include "esp_heap_caps.h"
#include "esp_lvgl_port.h"
#include "sdkconfig.h"

#define BUF_LINES 40

static void headless_flush(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
    (void)area;
    (void)px_map;
    lv_display_flush_ready(disp);
}

lv_display_t *bench_panel_init(void)
{
    lvgl_port_cfg_t port_cfg = ESP_LVGL_PORT_INIT_CONFIG();
    port_cfg.task_stack = 16384;
    if (lvgl_port_init(&port_cfg) != ESP_OK) return NULL;

    const uint32_t buf_bytes = CONFIG_BENCH_HRES * BUF_LINES * sizeof(uint16_t);
    void *buf = heap_caps_malloc(buf_bytes, MALLOC_CAP_8BIT);
    if (buf == NULL) return NULL;
    if (!lvgl_port_lock(0)) return NULL;
    lv_display_t *disp = lv_display_create(CONFIG_BENCH_HRES, CONFIG_BENCH_VRES);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(disp, buf, NULL, buf_bytes, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(disp, headless_flush);
    lvgl_port_unlock();
    return disp;
}

bool bench_panel_is_real(void) { return false; }
