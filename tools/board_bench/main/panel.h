// Copyright 2026 The a2ui-lvgl Authors
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include <stdbool.h>

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Brings up the board's panel and the LVGL port, and returns the display
 * (NULL on failure). The backlight is on when it returns. To bench another
 * board, add a file that implements these two functions and select it in
 * main/CMakeLists.txt. */
lv_display_t* bench_panel_init(void);

/* True when frames reach a real panel, so frame times mean something. */
bool bench_panel_is_real(void);

#ifdef __cplusplus
}
#endif
