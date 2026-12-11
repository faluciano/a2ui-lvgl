// Copyright 2026 The a2ui-lvgl Authors
// SPDX-License-Identifier: Apache-2.0
//
// Image, Video and AudioPlayer.
//
// Image validates its URL with the catalog's media URL rules
// (basic_catalog::is_allowed_media_url) and asks the application's
// ImageLoader for pixels. Until they arrive it shows a placeholder box sized
// by the variant with an image mark; a URL the rules reject, or a load that
// fails, shows a broken-image mark. Sizes follow the upstream renderers:
// `icon` and `avatar` are squares and `header` a full-width band; the other
// variants show the loaded picture at its own size and aspect ratio, never
// wider than the space it has (`smallFeature` at most 100 px wide,
// `largeFeature` at most 400 px high). `fit` maps onto lv_image's inner
// alignment (CSS object-fit), clipped to the box and its rounded corners.
//
// Video and AudioPlayer draw what the upstream renderers draw: a Video's
// 16:9 frame (its poster through the ImageLoader until playback shows
// frames), an AudioPlayer's description, and for both a play/pause button
// and a progress bar with the time. Playback comes from the application's
// MediaPlayer (media_player.h); without one the play button is disabled.

#include <algorithm>
#include <cstdio>

#include "a2ui/basic_catalog.h"
#include "a2ui_lvgl/media_player.h"
#include "basic_components.h"
#include "icon_paths.h"
#include "path_icon.h"

namespace a2ui_lvgl {
namespace basic {

namespace {

using a2ui::Json;

lv_image_align_t fit_to_align(const std::string& fit) {
  if (fit == "contain") return LV_IMAGE_ALIGN_CONTAIN;
  if (fit == "cover") return LV_IMAGE_ALIGN_COVER;
  if (fit == "none") return LV_IMAGE_ALIGN_CENTER;
  if (fit == "scaleDown") return LV_IMAGE_ALIGN_CONTAIN_DOWNSCALE;
  return LV_IMAGE_ALIGN_STRETCH;  // "fill" (the default)
}

/** The URL if the catalog's media URL rules allow it, else empty. */
std::string allowed_url(const NodeView& view, const char* key) {
  std::string url = view.string_prop(key);
  if (!a2ui::basic_catalog::is_allowed_media_url(url)) url.clear();
  return url;
}

int32_t mark_size(const Theme& t) { return t.icon_size > 0 ? t.icon_size : 24; }

/**
 * One image fetched through the ImageLoader into an lv_image: drops the
 * request when the URL changes or the owner goes away, and ignores answers
 * for an older URL.
 */
class ImageSlot {
 public:
  enum class State { Empty, Loading, Loaded, Failed };

  ~ImageSlot() { *alive_ = false; }

  /** `image` is the lv_image that shows the pixels; `on_change` runs after each state change. */
  void attach(lv_obj_t* image, std::function<void()> on_change) {
    image_ = image;
    on_change_ = std::move(on_change);
  }

  /**
   * Loads `url` (already validated; empty for none). `rejected` marks a URL
   * that was given but failed validation. Returns true when anything changed.
   */
  bool set(Surface& surface, const std::string& url, bool rejected, const ImageRequest& shape) {
    const State target = rejected ? State::Failed : State::Empty;
    if (url == url_ && (!url.empty() || state_ == target)) return false;
    url_ = url;
    request_.reset();
    ++generation_;
    if (image_) {
      lv_image_set_src(image_, nullptr);
      lv_obj_set_hidden(image_, true);
    }
    state_ = target;
    ImageLoader* loader = surface.services().image_loader;
    if (!url_.empty()) {
      state_ = loader ? State::Loading : State::Empty;
      if (loader) {
        ImageRequest req = shape;
        req.url = url_;
        a2ui::Ref<bool> alive = alive_;
        const uint32_t generation = generation_;
        ImageSlot* self = this;
        state_ = State::Loading;
        // The loader may answer synchronously, before request_ is assigned.
        std::shared_ptr<void> handle = loader->load(req, [alive, generation, self](const void* src) {
          if (!*alive || generation != self->generation_) return;
          self->deliver(src);
        });
        if (generation == generation_) request_ = std::move(handle);
      }
    }
    if (on_change_) on_change_();
    return true;
  }

  void reset() {
    request_.reset();
    ++generation_;
  }

  State state() const { return state_; }
  const std::string& url() const { return url_; }

 private:
  void deliver(const void* src) {
    if (state_ != State::Loading) return;  // Answered twice.
    if (src && image_) {
      lv_image_set_src(image_, src);
      lv_obj_set_hidden(image_, false);
      state_ = State::Loaded;
    } else {
      state_ = State::Failed;
    }
    if (on_change_) on_change_();
  }

  lv_obj_t* image_ = nullptr;
  std::function<void()> on_change_;
  std::string url_;
  State state_ = State::Empty;
  uint32_t generation_ = 0;
  std::shared_ptr<void> request_;
  a2ui::Ref<bool> alive_ = a2ui::make_ref<bool>(true);
};

const char* state_name(ImageSlot::State s) {
  switch (s) {
    case ImageSlot::State::Loading:
      return "loading";
    case ImageSlot::State::Loaded:
      return "loaded";
    case ImageSlot::State::Failed:
      return "failed";
    case ImageSlot::State::Empty:
      break;
  }
  return "empty";
}

/** Creates the lv_image that fills `box` (hidden until it has pixels). */
lv_obj_t* make_fill_image(lv_obj_t* box) {
  lv_obj_t* image = lv_image_create(box);
  lv_obj_set_size(image, lv_pct(100), lv_pct(100));
  lv_obj_set_clickable(image, false);
  lv_obj_set_event_bubble(image, true);
  lv_obj_set_hidden(image, true);
  return image;
}

class Image : public ComponentInstance {
 public:
  lv_obj_t* mount(NodeView& view, lv_obj_t* parent) override {
    view_ = &view;
    const Styles& s = styles(view);
    box_ = lv_obj_create(parent);
    lv_obj_remove_style_all(box_);
    lv_obj_add_style(box_, const_cast<lv_style_t*>(&s.placeholder_box), 0);
    lv_obj_add_style(box_, const_cast<lv_style_t*>(&s.leaf), 0);
    lv_obj_set_clickable(box_, false);
    lv_obj_set_scrollable(box_, false);
    mark_.create(box_);
    lv_obj_center(mark_.obj());
    image_ = make_fill_image(box_);
    slot_.attach(image_, [this] { show_state(); });
    lv_obj_add_event_cb(box_, on_size_changed, LV_EVENT_SIZE_CHANGED, this);
    return box_;
  }

  void update(NodeView& view) override {
    const Theme& t = view.theme();
    const std::string variant = view.string_prop("variant", "mediumFeature");
    const std::string fit = view.string_prop("fit", "fill");
    if (variant != variant_) {
      variant_ = variant;
      apply_size(t);
    }
    if (fit != fit_) {
      fit_ = fit;
      lv_image_set_inner_align(image_, fit_to_align(fit));
    }
    const std::string given = view.string_prop("url");
    const std::string url = allowed_url(view, "url");
    ImageRequest shape;
    shape.variant = variant_;
    shape.fit = fit_;
    shape.width = box_width_;
    shape.height = box_height_;
    if (!slot_.set(view.surface(), url, !given.empty() && url.empty(), shape)) show_state();
  }

  void unmount(NodeView&) override {
    slot_.reset();
    mark_.release();
    if (box_) lv_obj_remove_event_cb_with_user_data(box_, on_size_changed, this);
    box_ = nullptr;
  }

  void describe(const NodeView&, Json* out) const override {
    out->set("url", Json(slot_.url()));
    out->set("variant", Json(variant_));
    out->set("fit", Json(fit_));
    out->set("loaded", Json(slot_.state() == ImageSlot::State::Loaded));
    out->set("state", Json(state_name(slot_.state())));
    if (natural_w_ > 0) {
      out->set("naturalWidth", Json(static_cast<double>(natural_w_)));
      out->set("naturalHeight", Json(static_cast<double>(natural_h_)));
    }
  }

  void infer_accessibility(const NodeView& view, Accessibility* out) const override {
    out->role = "img";
    out->label = view.string_prop("description");
  }

 private:
  void show_state() {
    if (!view_ || !box_) return;
    const bool loaded = slot_.state() == ImageSlot::State::Loaded;
    natural_w_ = loaded ? lv_image_get_src_width(image_) : 0;
    natural_h_ = loaded ? lv_image_get_src_height(image_) : 0;
    apply_size(view_->theme());
    // A loaded image keeps the box's shape (corners, avatar circle) but not its fill.
    lv_obj_set_style_bg_opa(box_, loaded ? LV_OPA_TRANSP : LV_OPA_COVER, 0);
    lv_obj_set_hidden(mark_.obj(), loaded);
    if (!loaded) {
      const bool failed = slot_.state() == ImageSlot::State::Failed;
      // The mark never outgrows a small box (an icon-variant image).
      const int32_t box = box_height_ > 0 ? box_height_ : mark_size(view_->theme());
      int32_t size = mark_size(view_->theme());
      if (size > box * 2 / 3) size = box * 2 / 3;
      mark_.set(size > 0 ? icon_mask(view_->surface(), failed ? icon_paths::kBrokenImage : icon_paths::kImage, size)
                         : nullptr);
    }
  }

  /** Whether the box follows the picture's own size (every variant but icon, avatar and header). */
  bool natural() const {
    return natural_w_ > 0 && natural_h_ > 0 && variant_ != "icon" && variant_ != "avatar" && variant_ != "header";
  }

  void apply_size(const Theme& t) {
    if (!natural()) {
      apply_variant(t);
      return;
    }
    // The picture's own size, shrunk (keeping its aspect ratio) to the
    // variant's limit; max_width keeps it inside its parent, and the height
    // follows the width the layout gives it (on_size_changed).
    int32_t w = natural_w_;
    if (variant_ == "smallFeature" && w > t.image_small) w = t.image_small;
    if (variant_ == "largeFeature" && natural_h_ > t.image_large) {
      w = std::min<int32_t>(w, static_cast<int32_t>(int64_t{natural_w_} * t.image_large / natural_h_));
    }
    lv_obj_set_size(box_, w, height_for(w));
    lv_obj_set_style_max_width(box_, lv_pct(100), 0);
    lv_obj_set_style_min_width(box_, 0, 0);
  }

  int32_t height_for(int32_t width) const {
    return static_cast<int32_t>((int64_t{width} * natural_h_ + natural_w_ / 2) / natural_w_);
  }

  static void on_size_changed(lv_event_t* e) {
    auto* self = static_cast<Image*>(lv_event_get_user_data(e));
    if (!self->box_ || !self->natural()) return;
    // Narrowed by max_width (or a Row): keep the picture's aspect ratio.
    const int32_t h = self->height_for(lv_obj_get_width(self->box_));
    if (h != lv_obj_get_height(self->box_)) lv_obj_set_height(self->box_, h);
  }

  void apply_variant(const Theme& t) {
    int32_t w = lv_pct(100), h = t.image_medium * 3 / 4, max_w = t.image_large;
    int32_t radius = t.control_radius;
    if (variant_ == "icon") {
      w = h = max_w = t.image_icon;
      radius = 0;
    } else if (variant_ == "avatar") {
      w = h = max_w = t.image_avatar;
      radius = LV_RADIUS_CIRCLE;
    } else if (variant_ == "smallFeature") {
      w = h = max_w = t.image_small;
    } else if (variant_ == "largeFeature") {
      max_w = LV_COORD_MAX;
    } else if (variant_ == "header") {
      h = t.image_header;
      max_w = LV_COORD_MAX;
      radius = 0;
    }
    lv_obj_set_size(box_, w, h);
    lv_obj_set_style_max_width(box_, max_w, 0);
    // A full-width image in a Row sizes to content; keep it visible there.
    lv_obj_set_style_min_width(box_, LV_COORD_IS_PCT(w) ? t.image_small : 0, 0);
    lv_obj_set_style_radius(box_, radius, 0);
    box_width_ = LV_COORD_IS_PCT(w) ? 0 : w;
    box_height_ = h;
  }

  NodeView* view_ = nullptr;
  lv_obj_t* box_ = nullptr;
  lv_obj_t* image_ = nullptr;
  MaskIcon mark_;
  ImageSlot slot_;
  std::string variant_;
  std::string fit_;
  int32_t box_width_ = 0;
  int32_t box_height_ = 0;
  int32_t natural_w_ = 0;  // The loaded picture's size; 0 while there is none.
  int32_t natural_h_ = 0;
};

// --- Video and AudioPlayer ----------------------------------------------------------

std::string format_time(uint32_t ms) {
  const uint32_t total = ms / 1000;
  char buf[24];
  if (total >= 3600) {
    std::snprintf(buf, sizeof(buf), "%u:%02u:%02u", static_cast<unsigned>(total / 3600),
                  static_cast<unsigned>(total / 60 % 60), static_cast<unsigned>(total % 60));
  } else {
    std::snprintf(buf, sizeof(buf), "%u:%02u", static_cast<unsigned>(total / 60), static_cast<unsigned>(total % 60));
  }
  return buf;
}

const char* status_name(MediaStatus s, bool unavailable) {
  if (unavailable) return "unavailable";
  switch (s) {
    case MediaStatus::Loading:
      return "loading";
    case MediaStatus::Ready:
      return "ready";
    case MediaStatus::Playing:
      return "playing";
    case MediaStatus::Ended:
      return "ended";
    case MediaStatus::Failed:
      return "failed";
  }
  return "loading";
}

/**
 * The shared part of Video and AudioPlayer: a column holding the
 * component's own content (`content_`) above a controls row (play/pause or
 * an error mark, the progress bar, the time), and the MediaSession.
 */
class MediaBase : public ComponentInstance {
 public:
  explicit MediaBase(bool video) : video_(video) {}
  ~MediaBase() override { *alive_ = false; }

  lv_obj_t* mount(NodeView& view, lv_obj_t* parent) override {
    view_ = &view;
    const Styles& s = styles(view);
    const Theme& t = view.theme();
    root_ = make_container(parent, s);
    lv_obj_add_style(root_, const_cast<lv_style_t*>(&s.leaf), 0);
    lv_obj_set_size(root_, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(root_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(root_, 4, 0);
    mount_content(view, root_);

    controls_ = make_container(root_, s);
    lv_obj_set_size(controls_, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(controls_, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(controls_, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(controls_, t.leaf_margin, 0);

    button_ = lv_button_create(controls_);
    lv_obj_remove_style_all(button_);
    lv_obj_add_style(button_, const_cast<lv_style_t*>(&s.button), 0);
    lv_obj_add_style(button_, const_cast<lv_style_t*>(&s.button_borderless), 0);
    lv_obj_add_style(button_, const_cast<lv_style_t*>(&s.pressed), LV_STATE_PRESSED);
    lv_obj_add_style(button_, const_cast<lv_style_t*>(&s.disabled), LV_STATE_DISABLED);
    lv_obj_set_size(button_, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_scrollable(button_, false);
    button_icon_.create(button_);
    add_event<MediaBase, &MediaBase::on_button>(button_, LV_EVENT_CLICKED, this);

    // Same padding as the Slider component, so the knob is never clipped.
    lv_obj_t* track = make_container(controls_, s);
    lv_obj_set_height(track, LV_SIZE_CONTENT);
    lv_obj_set_flex_grow(track, 1);
    lv_obj_set_style_pad_hor(track, 8, 0);
    lv_obj_set_style_pad_ver(track, 8, 0);
    progress_ = lv_slider_create(track);
    lv_obj_set_width(progress_, lv_pct(100));
    lv_obj_set_height(progress_, 4);
    lv_slider_set_range(progress_, 0, 1);
    add_event<MediaBase, &MediaBase::on_seek>(progress_, LV_EVENT_RELEASED, this);

    time_ = lv_label_create(controls_);
    lv_obj_add_style(time_, const_cast<lv_style_t*>(&s.caption), 0);
    lv_label_set_text_static(time_, "");
    lv_obj_set_hidden(time_, true);
    show();
    return root_;
  }

  void update(NodeView& view) override {
    update_content(view);
    const std::string given = view.string_prop("url");
    const std::string url = allowed_url(view, "url");
    if (url == url_ && (rejected_ == (!given.empty() && url.empty()))) {
      show();
      return;
    }
    url_ = url;
    rejected_ = !given.empty() && url.empty();
    open(view);
  }

  void unmount(NodeView&) override {
    *alive_ = false;
    session_.reset();
    button_icon_.release();
    unmount_content();
  }

  void describe(const NodeView& view, Json* out) const override {
    out->set("url", Json(url_));
    out->set("status", Json(status_name(state_.status, unavailable_)));
    out->set("positionMs", Json(static_cast<double>(state_.position_ms)));
    out->set("durationMs", Json(static_cast<double>(state_.duration_ms)));
    out->set("playEnabled", Json(button_ && !lv_obj_has_state(button_, LV_STATE_DISABLED)));
    out->set("time", Json(time_ ? std::string(lv_label_get_text(time_)) : std::string()));
    describe_content(view, out);
  }

  bool simulate_gesture(NodeView&) override {
    if (!button_ || lv_obj_has_state(button_, LV_STATE_DISABLED)) return false;
    lv_obj_send_event(button_, LV_EVENT_CLICKED, nullptr);
    return true;
  }

  bool simulate_input(NodeView&, const Json& value) override {
    if (!value.is_number() || !session_ || !session_->can_seek()) return false;
    const double v = value.as_number();
    lv_slider_set_value(progress_, v < 0 ? 0 : static_cast<int32_t>(v), LV_ANIM_OFF);
    lv_obj_send_event(progress_, LV_EVENT_RELEASED, nullptr);
    return true;
  }

 protected:
  virtual void mount_content(NodeView& view, lv_obj_t* root) = 0;
  virtual void update_content(NodeView& view) = 0;
  virtual void unmount_content() {}
  virtual void describe_content(const NodeView& view, Json* out) const {}
  /** The frame box a Video draws into (0 x 0 for audio). */
  virtual void frame_size(int32_t* w, int32_t* h) const {
    *w = 0;
    *h = 0;
  }
  /** A state arrived or the session changed; `failed` covers rejected URLs and failed sessions. */
  virtual void show_content(const MediaState& state, bool failed) {}

  NodeView* view_ = nullptr;
  bool video_;

 private:
  void open(NodeView& view) {
    session_.reset();
    *alive_ = false;
    alive_ = a2ui::make_ref<bool>(true);
    state_ = MediaState{};
    MediaPlayer* player = view.surface().services().media_player;
    unavailable_ = !player || url_.empty();
    if (rejected_) {
      unavailable_ = false;
      state_.status = MediaStatus::Failed;
    } else if (!unavailable_) {
      MediaRequest req;
      req.url = url_;
      req.video = video_;
      frame_size(&req.width, &req.height);
      a2ui::Ref<bool> alive = alive_;
      MediaBase* self = this;
      // The player may report synchronously, before session_ is assigned.
      a2ui::Ref<MediaSession> session = player->open(req, [alive, self](const MediaState& st) {
        if (!*alive) return;
        self->state_ = st;
        self->show();
      });
      if (*alive) {
        session_ = std::move(session);
        if (!session_) state_.status = MediaStatus::Failed;
      }
    }
    show();
  }

  void show() {
    if (!button_ || !view_) return;
    const Theme& t = view_->theme();
    const bool failed = state_.status == MediaStatus::Failed && !unavailable_;
    const bool playing = !unavailable_ && state_.status == MediaStatus::Playing;
    const bool can_play = !unavailable_ && session_ &&
                          (state_.status == MediaStatus::Ready || state_.status == MediaStatus::Playing ||
                           state_.status == MediaStatus::Ended);
    const char* icon = failed ? icon_paths::kErrorOutline
                              : icon_paths::catalog_icon(playing ? "pause" : "play");
    button_icon_.set(icon_mask(view_->surface(), icon, mark_size(t)));
    lv_obj_set_style_text_color(button_, failed ? t.error : t.primary, 0);
    if (can_play) {
      lv_obj_remove_state(button_, LV_STATE_DISABLED);
    } else {
      lv_obj_add_state(button_, LV_STATE_DISABLED);
    }

    const bool seekable = can_play && session_->can_seek() && state_.duration_ms > 0;
    if (!lv_obj_has_state(progress_, LV_STATE_PRESSED)) {
      const int32_t max = state_.duration_ms > 0 ? static_cast<int32_t>(state_.duration_ms) : 1;
      int32_t pos = static_cast<int32_t>(state_.position_ms);
      if (pos > max) pos = max;
      if (state_.duration_ms == 0) pos = 0;
      lv_slider_set_range(progress_, 0, max);
      lv_slider_set_value(progress_, pos, LV_ANIM_OFF);
    }
    lv_obj_set_clickable(progress_, seekable);
    lv_obj_set_style_opa(progress_, seekable ? LV_OPA_COVER : LV_OPA_TRANSP, LV_PART_KNOB);
    if (can_play || state_.status == MediaStatus::Playing) {
      lv_obj_remove_state(progress_, LV_STATE_DISABLED);
    } else {
      lv_obj_add_state(progress_, LV_STATE_DISABLED);
    }

    const bool timed = !unavailable_ && !failed && (state_.duration_ms > 0 || state_.position_ms > 0);
    if (timed) {
      std::string text = format_time(state_.position_ms);
      if (state_.duration_ms > 0) text += " / " + format_time(state_.duration_ms);
      set_label_text(time_, text);
    } else {
      set_label_text(time_, "");
    }
    lv_obj_set_hidden(time_, !timed);
    show_content(state_, failed);
  }

  void on_button(lv_event_t*) {
    if (!session_) return;
    a2ui::Ref<MediaSession> keep = session_;  // A callback may replace it.
    if (state_.status == MediaStatus::Playing) {
      keep->pause();
    } else {
      if (state_.status == MediaStatus::Ended && keep->can_seek()) keep->seek(0);
      keep->play();
    }
  }

  void on_seek(lv_event_t*) {
    if (!session_ || !session_->can_seek() || state_.duration_ms == 0) return;
    a2ui::Ref<MediaSession> keep = session_;
    keep->seek(static_cast<uint32_t>(lv_slider_get_value(progress_)));
  }

  lv_obj_t* root_ = nullptr;
  lv_obj_t* controls_ = nullptr;
  lv_obj_t* button_ = nullptr;
  lv_obj_t* progress_ = nullptr;
  lv_obj_t* time_ = nullptr;
  MaskIcon button_icon_;
  std::string url_;
  bool rejected_ = false;
  bool unavailable_ = true;
  MediaState state_;
  a2ui::Ref<MediaSession> session_;
  a2ui::Ref<bool> alive_ = a2ui::make_ref<bool>(true);
};

/**
 * Video: a 16:9 frame the width of its container showing, in order of
 * preference, the session's current frame, the poster (`posterUrl` through
 * the ImageLoader, cover fit), or a video mark (crossed out once playback
 * failed), above the controls.
 */
class Video : public MediaBase {
 public:
  Video() : MediaBase(true) {}

 protected:
  void mount_content(NodeView& view, lv_obj_t* root) override {
    const Styles& s = styles(view);
    frame_box_ = lv_obj_create(root);
    lv_obj_remove_style_all(frame_box_);
    lv_obj_add_style(frame_box_, const_cast<lv_style_t*>(&s.placeholder_box), 0);
    lv_obj_set_width(frame_box_, lv_pct(100));
    lv_obj_set_height(frame_box_, view.theme().image_medium * 9 / 16);
    lv_obj_set_clickable(frame_box_, false);
    lv_obj_set_scrollable(frame_box_, false);
    add_event<Video, &Video::on_resize>(frame_box_, LV_EVENT_SIZE_CHANGED, this);
    mark_.create(frame_box_);
    lv_obj_center(mark_.obj());
    poster_ = make_fill_image(frame_box_);
    lv_image_set_inner_align(poster_, LV_IMAGE_ALIGN_COVER);
    frame_ = make_fill_image(frame_box_);
    lv_image_set_inner_align(frame_, LV_IMAGE_ALIGN_CONTAIN);
    poster_slot_.attach(poster_, [this] { show_frame(); });
  }

  void update_content(NodeView& view) override {
    const std::string given = view.string_prop("posterUrl");
    const std::string url = allowed_url(view, "posterUrl");
    ImageRequest shape;
    shape.variant = "video";
    shape.fit = "cover";
    frame_size(&shape.width, &shape.height);
    poster_slot_.set(view.surface(), url, !given.empty() && url.empty(), shape);
  }

  void unmount_content() override {
    poster_slot_.reset();
    mark_.release();
  }

  void describe_content(const NodeView&, Json* out) const override {
    out->set("posterUrl", Json(poster_slot_.url()));
    out->set("poster", Json(state_name(poster_slot_.state())));
    out->set("showing", Json(showing_));
  }

  void infer_accessibility(const NodeView& view, Accessibility* out) const override { out->role = "video"; }

  void frame_size(int32_t* w, int32_t* h) const override {
    *w = frame_box_ ? lv_obj_get_width(frame_box_) : 0;
    *h = frame_box_ ? lv_obj_get_height(frame_box_) : 0;
  }

  void show_content(const MediaState& state, bool failed) override {
    frame_src_ = failed ? nullptr : state.frame;
    failed_ = failed;
    show_frame();
  }

 private:
  void show_frame() {
    if (!frame_box_ || !view_) return;
    const bool poster = poster_slot_.state() == ImageSlot::State::Loaded && !failed_;
    if (frame_src_) {
      if (lv_image_get_src(frame_) != frame_src_) {
        lv_image_set_src(frame_, frame_src_);
      } else {
        lv_obj_invalidate(frame_);  // Same buffer, new pixels.
      }
    }
    lv_obj_set_hidden(frame_, frame_src_ == nullptr);
    lv_obj_set_hidden(poster_, !poster || frame_src_ != nullptr);
    const bool mark = !frame_src_ && !poster;
    lv_obj_set_hidden(mark_.obj(), !mark);
    if (mark) {
      mark_.set(icon_mask(view_->surface(), failed_ ? icon_paths::kVideocamOff : icon_paths::kVideocam,
                          mark_size(view_->theme()) * 2));
    }
    // Frames and posters sit on black, like a player; the placeholder keeps its fill.
    lv_obj_set_style_bg_color(frame_box_, mark ? view_->theme().control : lv_color_black(), 0);
    showing_ = frame_src_ ? "frame" : poster ? "poster" : failed_ ? "failed" : "placeholder";
  }

  void on_resize(lv_event_t*) {
    const int32_t w = lv_obj_get_width(frame_box_);
    if (w > 0) {
      const int32_t h = w * 9 / 16;
      if (lv_obj_get_height(frame_box_) != h) lv_obj_set_height(frame_box_, h);
    }
  }

  lv_obj_t* frame_box_ = nullptr;
  lv_obj_t* poster_ = nullptr;
  lv_obj_t* frame_ = nullptr;
  MaskIcon mark_;
  ImageSlot poster_slot_;
  const void* frame_src_ = nullptr;
  bool failed_ = false;
  const char* showing_ = "placeholder";
};

/** AudioPlayer: its description (caption text, hidden when empty) above the controls. */
class AudioPlayer : public MediaBase {
 public:
  AudioPlayer() : MediaBase(false) {}

 protected:
  void mount_content(NodeView& view, lv_obj_t* root) override {
    const Styles& s = styles(view);
    description_ = lv_label_create(root);
    lv_obj_add_style(description_, const_cast<lv_style_t*>(&s.caption), 0);
    lv_obj_set_width(description_, lv_pct(100));
    lv_label_set_long_mode(description_, LV_LABEL_LONG_MODE_WRAP);
    lv_label_set_text_static(description_, "");
  }

  void update_content(NodeView& view) override {
    const std::string d = view.string_prop("description");
    set_label_text(description_, d);
    lv_obj_set_hidden(description_, d.empty());
  }

  void describe_content(const NodeView&, Json* out) const override {
    out->set("description", Json(std::string(lv_label_get_text(description_))));
  }

  void infer_accessibility(const NodeView& view, Accessibility* out) const override {
    out->role = "audio";
    out->label = view.string_prop("description");
  }

 private:
  lv_obj_t* description_ = nullptr;
};

}  // namespace

std::unique_ptr<ComponentInstance> make_image() { return std::make_unique<Image>(); }
std::unique_ptr<ComponentInstance> make_video() { return std::make_unique<Video>(); }
std::unique_ptr<ComponentInstance> make_audio_player() { return std::make_unique<AudioPlayer>(); }

}  // namespace basic
}  // namespace a2ui_lvgl
