/* Copyright 2026 The a2ui-lvgl Authors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Panel bring-up for the Elecrow CrowPanel Advanced 7" (ESP32-P4, EK79007,
 * 1024x600 over two-lane MIPI-DSI), the board the bench was first run on.
 * Pins and timings are Elecrow's reference values. For another board, replace
 * this file with one that returns an LVGL display.
 */
#include "panel.h"

#include "driver/ledc.h"
#include "esp_check.h"
#include "esp_lcd_ek79007.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_ldo_regulator.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"

#define H_RES 1024
#define V_RES 600
#define BACKLIGHT_GPIO 31

static const char *TAG = "panel";

static esp_lcd_panel_handle_t s_panel;
static esp_lcd_panel_io_handle_t s_dbi_io;

static esp_err_t panel_init(void)
{
    /* The DSI PHY is powered from internal LDO channel 3 at 2.5 V. */
    esp_ldo_channel_handle_t ldo = NULL;
    esp_ldo_channel_config_t ldo_cfg = {.chan_id = 3, .voltage_mv = 2500};
    ESP_RETURN_ON_ERROR(esp_ldo_acquire_channel(&ldo_cfg, &ldo), TAG, "mipi ldo");

    esp_lcd_dsi_bus_handle_t bus = NULL;
    esp_lcd_dsi_bus_config_t bus_cfg = {
        .bus_id = 0,
        .num_data_lanes = 2,
        .phy_clk_src = MIPI_DSI_PHY_CLK_SRC_DEFAULT,
        .lane_bit_rate_mbps = 900,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_dsi_bus(&bus_cfg, &bus), TAG, "dsi bus");

    esp_lcd_dbi_io_config_t dbi_cfg = {.virtual_channel = 0, .lcd_cmd_bits = 8, .lcd_param_bits = 8};
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_dbi(bus, &dbi_cfg, &s_dbi_io), TAG, "dbi io");

    esp_lcd_dpi_panel_config_t dpi_cfg = {
        .dpi_clk_src = MIPI_DSI_DPI_CLK_SRC_DEFAULT,
        .dpi_clock_freq_mhz = 51, /* about 56 Hz refresh */
        .virtual_channel = 0,
        .in_color_format = LCD_COLOR_FMT_RGB565,
        .out_color_format = LCD_COLOR_FMT_RGB565,
        .num_fbs = 2,
        .video_timing = {
            .h_size = H_RES,
            .v_size = V_RES,
            .hsync_back_porch = 160,
            .hsync_pulse_width = 70,
            .hsync_front_porch = 160,
            .vsync_back_porch = 23,
            .vsync_pulse_width = 10,
            .vsync_front_porch = 12,
        },
    };
    ek79007_vendor_config_t vendor_cfg = {
        .mipi_config = {.dsi_bus = bus, .dpi_config = &dpi_cfg},
    };
    esp_lcd_panel_dev_config_t panel_cfg = {
        .reset_gpio_num = -1,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
        .vendor_config = &vendor_cfg,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_ek79007(s_dbi_io, &panel_cfg, &s_panel), TAG, "ek79007");
    ESP_RETURN_ON_ERROR(esp_lcd_dpi_panel_enable_dma2d(s_panel), TAG, "dma2d");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(s_panel), TAG, "panel reset");
    return esp_lcd_panel_init(s_panel);
}

static esp_err_t backlight_on(void)
{
    ledc_timer_config_t timer_cfg = {
        .clk_cfg = LEDC_USE_PLL_DIV_CLK,
        .duty_resolution = LEDC_TIMER_11_BIT,
        .freq_hz = 30000,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .timer_num = LEDC_TIMER_0,
    };
    ESP_RETURN_ON_ERROR(ledc_timer_config(&timer_cfg), TAG, "ledc timer");
    ledc_channel_config_t channel_cfg = {
        .gpio_num = BACKLIGHT_GPIO,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = LEDC_TIMER_0,
        .duty = (1 << 11) * 80 / 100,
        .hpoint = 0,
    };
    return ledc_channel_config(&channel_cfg);
}

lv_display_t *bench_panel_init(void)
{
    if (panel_init() != ESP_OK) return NULL;

    lvgl_port_cfg_t port_cfg = ESP_LVGL_PORT_INIT_CONFIG();
    port_cfg.task_stack = 16384;
    if (lvgl_port_init(&port_cfg) != ESP_OK) return NULL;

    lvgl_port_display_cfg_t disp_cfg = {
        .io_handle = s_dbi_io,
        .panel_handle = s_panel,
        .control_handle = s_panel,
        .buffer_size = H_RES * V_RES,
        .double_buffer = true,
        .hres = H_RES,
        .vres = V_RES,
        .color_format = LV_COLOR_FORMAT_RGB565,
        /* Two full frames in PSRAM; DMA2D reads them directly. */
        .flags = {.buff_spiram = true, .direct_mode = true},
    };
    lvgl_port_display_dsi_cfg_t dsi_cfg = {.flags.avoid_tearing = true};
    lv_display_t *disp = lvgl_port_add_disp_dsi(&disp_cfg, &dsi_cfg);
    if (disp == NULL) return NULL;
    if (backlight_on() != ESP_OK) ESP_LOGW(TAG, "backlight");
    return disp;
}

bool bench_panel_is_real(void) { return true; }
