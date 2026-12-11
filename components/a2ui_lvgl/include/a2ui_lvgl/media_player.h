// Copyright 2026 The a2ui-lvgl Authors
// SPDX-License-Identifier: Apache-2.0
//
// Playback for Video and AudioPlayer is the application's job: a board may
// stream MJPEG through a hardware JPEG decoder, play audio over I2S, hand the
// URL to a companion device, or play nothing. The components draw the
// catalog's UI (a Video's frame and poster, an AudioPlayer's description,
// and play/pause with a progress bar for both), validate the URL with the
// catalog's media URL rules, and ask the MediaPlayer for a session.
//
// Without a MediaPlayer, or until a session reports that it is ready, the
// play button is disabled; a Video shows its poster (through the
// ImageLoader) or a placeholder. A failed session shows an error mark in
// place of the play button, as the upstream renderers do.

#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include "a2ui/ref.h"
#include "lvgl.h"

namespace a2ui_lvgl {

struct MediaRequest {
  /** The validated URL (http(s), data: or relative). */
  std::string url;
  /** True for Video (frames wanted), false for AudioPlayer. */
  bool video = false;
  /** The frame box a Video draws into, in pixels (0 before layout). */
  int32_t width = 0;
  int32_t height = 0;
};

enum class MediaStatus {
  Loading,  // Opening; the play button stays disabled.
  Ready,    // Can play (paused, or not started).
  Playing,
  Ended,    // Played to the end; play starts again from the beginning.
  Failed,   // Cannot play this URL; an error mark replaces the play button.
};

struct MediaState {
  MediaStatus status = MediaStatus::Loading;
  /** Playback position and length in milliseconds; duration 0 when unknown. */
  uint32_t position_ms = 0;
  uint32_t duration_ms = 0;
  /**
   * Video only: the current frame, anything lv_image_set_src accepts. It
   * must stay valid until the next state with a different frame, or until
   * the session is dropped. Null keeps showing the poster.
   * Calling with the same pointer after rewriting its pixels redraws it.
   */
  const void* frame = nullptr;
};

/** Reports a session's state. Call on the LVGL task; harmless after the session was dropped. */
using MediaStateListener = std::function<void(const MediaState& state)>;

/**
 * One opened URL. Dropping the last reference stops playback and releases
 * it. Create sessions with a2ui::make_ref (a2ui/ref.h).
 */
class MediaSession {
 public:
  virtual ~MediaSession() = default;
  virtual void play() = 0;
  virtual void pause() = 0;
  /** Seeks to `position_ms`; only called when can_seek() is true. */
  virtual void seek(uint32_t position_ms) {}
  /** True to let the user drag the progress bar. */
  virtual bool can_seek() const { return false; }
};

class MediaPlayer {
 public:
  virtual ~MediaPlayer() = default;
  /**
   * Opens `request.url`. May call `on_state` synchronously. Returns null when
   * this player cannot play it (the component shows the failure). The
   * component drops the session when the URL changes or it is unmounted.
   */
  virtual a2ui::Ref<MediaSession> open(const MediaRequest& request, MediaStateListener on_state) = 0;
};

}  // namespace a2ui_lvgl
