// Copyright 2026 The a2ui-lvgl Authors
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Brings up the board's panel and the LVGL port, and returns the display
 * (NULL on failure). The backlight is on when it returns. */
lv_display_t* bench_panel_init(void);

#ifdef __cplusplus
}
#endif
