// Copyright 2026 The a2ui-lvgl Authors
// SPDX-License-Identifier: Apache-2.0

#include "demo_player.h"

#include <cstring>

#include "lvgl.h"

extern "C" void lv_image_cache_drop(const void* src);

namespace {

using a2ui_lvgl::MediaState;
using a2ui_lvgl::MediaStatus;

constexpr uint32_t kVideoMs = 30000;
constexpr uint32_t kAudioMs = 95000;
constexpr uint32_t kFrameMs = 40;  // 25 frames a second.
constexpr int32_t kFrameW = 320;
constexpr int32_t kFrameH = 180;

class DemoSession : public a2ui_lvgl::MediaSession {
 public:
  DemoSession(bool video, a2ui_lvgl::MediaStateListener on_state) : video_(video), on_state_(std::move(on_state)) {
    state_.status = MediaStatus::Ready;
    state_.duration_ms = video ? kVideoMs : kAudioMs;
    if (video_) {
      frame_ = lv_draw_buf_create(kFrameW, kFrameH, LV_COLOR_FORMAT_RGB565, LV_STRIDE_AUTO);
      if (frame_) lv_draw_buf_to_image(frame_, &image_);
    }
    timer_ = lv_timer_create(&DemoSession::on_timer, kFrameMs, this);
    lv_timer_pause(timer_);
  }

  ~DemoSession() override {
    lv_timer_delete(timer_);
    if (frame_) {
      lv_image_cache_drop(&image_);
      lv_draw_buf_destroy(frame_);
    }
  }

  void start() { report(); }

  void play() override {
    if (state_.status == MediaStatus::Ended) state_.position_ms = 0;
    state_.status = MediaStatus::Playing;
    last_tick_ = lv_tick_get();
    lv_timer_resume(timer_);
    draw();
    report();
  }

  void pause() override {
    state_.status = MediaStatus::Ready;
    lv_timer_pause(timer_);
    report();
  }

  void seek(uint32_t ms) override {
    state_.position_ms = ms < state_.duration_ms ? ms : state_.duration_ms;
    if (state_.status == MediaStatus::Ended) state_.status = MediaStatus::Ready;
    draw();
    report();
  }

  bool can_seek() const override { return true; }

 private:
  static void on_timer(lv_timer_t* t) { static_cast<DemoSession*>(lv_timer_get_user_data(t))->tick(); }

  void tick() {
    const uint32_t now = lv_tick_get();
    state_.position_ms += lv_tick_diff(now, last_tick_);
    last_tick_ = now;
    if (state_.position_ms >= state_.duration_ms) {
      state_.position_ms = state_.duration_ms;
      state_.status = MediaStatus::Ended;
      lv_timer_pause(timer_);
    }
    draw();
    report();
  }

  /** Eight colour bars scrolling sideways, with a white bar marking the position. */
  void draw() {
    if (!frame_) return;
    static const uint16_t kBars[8] = {0xFFFF, 0xFFE0, 0x07FF, 0x07E0, 0xF81F, 0xF800, 0x001F, 0x0000};
    const int32_t shift = static_cast<int32_t>(state_.position_ms / 8) % kFrameW;
    const int32_t mark = static_cast<int32_t>(static_cast<uint64_t>(state_.position_ms) * kFrameW / state_.duration_ms);
    for (int32_t y = 0; y < kFrameH; ++y) {
      auto* row = reinterpret_cast<uint16_t*>(frame_->data + y * frame_->header.stride);
      for (int32_t x = 0; x < kFrameW; ++x) {
        row[x] = y >= kFrameH - 8 ? (x <= mark ? 0xFFFF : 0x4208) : kBars[((x + shift) % kFrameW) * 8 / kFrameW];
      }
    }
    lv_image_cache_drop(&image_);
    state_.frame = &image_;
  }

  void report() {
    a2ui_lvgl::MediaStateListener cb = on_state_;  // The listener may drop this session.
    cb(state_);
  }

  bool video_;
  a2ui_lvgl::MediaStateListener on_state_;
  MediaState state_;
  lv_timer_t* timer_ = nullptr;
  uint32_t last_tick_ = 0;
  lv_draw_buf_t* frame_ = nullptr;
  lv_image_dsc_t image_{};
};

}  // namespace

a2ui::Ref<a2ui_lvgl::MediaSession> DemoMediaPlayer::open(const a2ui_lvgl::MediaRequest& request,
                                                         a2ui_lvgl::MediaStateListener on_state) {
  auto session = a2ui::make_ref<DemoSession>(request.video, std::move(on_state));
  session->start();
  return session;
}
