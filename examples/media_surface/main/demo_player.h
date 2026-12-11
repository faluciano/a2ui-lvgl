// Copyright 2026 The a2ui-lvgl Authors
// SPDX-License-Identifier: Apache-2.0
//
// A stand-in MediaPlayer for the example. It decodes nothing: a session
// "plays" any URL for a fixed length, advancing its position on an LVGL
// timer, and a Video session draws test frames (moving colour bars) into an
// RGB565 buffer, so the whole path from MediaPlayer to the Video component's
// frame is exercised on the device. A real application would decode here:
// MJPEG through the ESP32-P4's JPEG engine, audio over I2S, and so on.

#pragma once

#include "a2ui_lvgl/media_player.h"

class DemoMediaPlayer : public a2ui_lvgl::MediaPlayer {
 public:
  a2ui::Ref<a2ui_lvgl::MediaSession> open(const a2ui_lvgl::MediaRequest& request,
                                          a2ui_lvgl::MediaStateListener on_state) override;
};
