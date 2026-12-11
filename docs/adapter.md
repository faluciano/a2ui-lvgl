# The LVGL adapter

`a2ui_lvgl` draws A2UI surfaces with LVGL 9 widgets. It follows the upstream
framework adapter blueprint (`third_party/a2ui/blueprints/modules/a2ui_framework_adapter.blueprint.md`),
in its imperative form: each component has `mount`, `update` and `unmount`.

## Minimal use

```cpp
auto catalog = a2ui::basic_catalog::load().value();  // load(true): schemas in flash

a2ui::MessageProcessorOptions options;
options.forward_actions = true;
options.outbound_listener = [](const a2ui::Json& message) {
  send_to_agent(message.dump());
};
a2ui::MessageProcessor processor({catalog}, std::move(options));

processor.process_text(json);                       // from your transport

a2ui_lvgl::SurfaceConfig config;
config.registry = &a2ui_lvgl::basic_registry();     // or your own registry
a2ui_lvgl::Surface view(*processor.model().get_surface("main"), lv_screen_active(), config);
```

## The host loop

```cpp
for (;;) {
  processor.tick(esp_timer_get_time() / 1000);  // Agent call timeouts (default 30 s).
  lv_timer_handler();
  // processor.process_text(...) for each framed message from the transport.
}
```

Without `tick()`, agent calls never time out.

## Messages to the agent

The outbound listener receives complete renderer-to-agent messages, ready to
serialize:

| Message | When |
|---|---|
| `action` | The user triggers a component's action. Only with `forward_actions = true`. |
| `callAgentFunction` | A binding or action calls a function the device cannot run itself. |
| `rendererFunctionResponse` | The reply to the agent's `callRendererFunction`. |
| `error` | A message from the agent was rejected. |

Without an outbound listener, functions the renderer cannot run locally fail
instead of being sent to the agent.

With `forward_actions = false` (the default, as in the upstream SDKs), read
actions from `processor.model().on_action()` and wrap each one as
`{"version": "1.0", "action": ...}` yourself. That is also the place to
filter or handle an action on the device.

Failures inside one surface, such as a function that fails while a binding is
evaluated, are reported on that surface's `on_error()` and are not sent to the
agent automatically.

To learn when surfaces appear and disappear, subscribe to
`processor.model().on_surface_created()` and `on_surface_deleted()`.

## Threading and lifetime

Call everything from the LVGL task (or with the LVGL lock held). `Surface`
owns a `NodeResolver`, renders its root node and tears down when destroyed,
when the surface is deleted (`deleteSurface`), or when its container is
deleted from outside. Each node is a `NodeView` keyed by instance id: a
reorder moves objects, a type change recreates them, and pending,
unknown-type or cyclic nodes render nothing (no object, no layout slot)
unless `SurfaceConfig::fallbacks` supplies a view.

## Custom components

Components are `ComponentInstance` objects (blueprint Form 4: `mount`,
`update`, `unmount`) created by a `ComponentRegistry` keyed by component
type and, optionally, catalog id. `register_basic_components()` fills one
with the basic catalog; replace any entry with your own widget.

```cpp
a2ui_lvgl::ComponentRegistry registry = a2ui_lvgl::basic_registry();  // copy
registry.add({"Video", "", [] { return std::make_unique<MyVideoView>(); }});
config.registry = &registry;
```

`MyVideoView` derives from `a2ui_lvgl::ComponentInstance`
(`a2ui_lvgl/component.h`). The basic catalog widgets under
`components/a2ui_lvgl/src/catalog/basic/` are the reference.

## Theme

Presentation comes from `a2ui_lvgl::Theme` (colours, fonts, spacing; v1.0
has no protocol theme). Leaf components and outlined containers carry a
uniform margin, Row/Column/List none; text colour reaches `Text` and `Icon`
through LVGL style inheritance; cards are outlined and transparent.

### Bold and italic

The built-in Montserrat fonts have one weight and no italic, so by default
`**bold**` and `*italic*` runs show in the body font. Give the theme the
faces and the runs use them; `Theme::code` works the same way for code.

Convert the faces you need with
[lv_font_conv](https://github.com/lvgl/lv_font_conv), at the body size and
only for the characters you show:

```sh
npx lv_font_conv --font Montserrat-Bold.ttf --size 14 --bpp 4 \
  --range 0x20-0x7E --format lvgl --lv-include lvgl.h \
  -o lv_font_montserrat_bold_14.c
```

Add the `.c` files to your app and set the fonts:

```cpp
LV_FONT_DECLARE(lv_font_montserrat_bold_14);
LV_FONT_DECLARE(lv_font_montserrat_italic_14);

a2ui_lvgl::Theme theme = a2ui_lvgl::Theme::light();
theme.bold = &lv_font_montserrat_bold_14;
theme.italic = &lv_font_montserrat_italic_14;
config.theme = &theme;  // SurfaceConfig; the surface copies the theme.
```

Each face costs flash only in apps that link it; the adapter ships none.
With `LV_USE_TINY_TTF`, `lv_tiny_ttf_create_data()` can instead render a
`.ttf` kept in flash at any size, at the cost of a glyph cache in RAM.

### Missing glyphs and fallback fonts

LVGL's built-in Montserrat fonts only include ASCII (`0x20-0x7E`), `°`
(`0xB0`), `•` (`0x2022`) and `LV_SYMBOL_*` icons. To keep common symbols
from drawing as empty boxes:

- `Text` drops invisible Unicode variation selectors (`U+FE0E`, `U+FE0F`),
  such as the trailing selector on `☀️`.
- `Theme::fallback` defaults to `a2ui_lvgl::symbol_fallback_font()`, which
  `Surface` chains onto every font in the theme (via `lv_font_t::fallback`,
  after any fallback a font already has). It rasterizes a small set of
  arrows (`← ↑ → ↓ ↔`), stars (`★ ☆`), weather symbols (`☀ ☁ ⛅ ⚡ ❄`),
  checkmarks (`✓ ✔ ✕ ✖ ⚠`), dashes (`– —`), curly quotes (`‘ ’ “ ”`),
  ellipsis (`…`), middle dot (`·`) and math signs (`± × ÷ −`) at each
  font's size with no persistent glyph cache.

For characters outside that set — accented Latin (`0xA0-0xFF`,
`0x0100-0x017F`), Greek/Cyrillic (`0x0370-0x04FF`), currency or
typographic symbols (`0x2000-0x21FF`), CJK, or full emoji — convert a font
covering the ranges you need with `lv_font_conv` and assign it to
`Theme::fallback` (or set `lv_font_t::fallback` on individual fonts;
`Surface` preserves any existing fallback ahead of `Theme::fallback`):

```sh
npx lv_font_conv --font NotoSansSymbols2-Regular.ttf --size 14 --bpp 4 \
  --range 0x2190-0x21FF,0x2600-0x26FF --format lvgl --lv-include lvgl.h \
  -o lv_font_symbols_14.c
```

```cpp
LV_FONT_DECLARE(lv_font_symbols_14);

a2ui_lvgl::Theme theme = a2ui_lvgl::Theme::light();
theme.fallback = &lv_font_symbols_14;  // or nullptr to disable fallback
config.theme = &theme;
```

## Host hooks

Host hooks (`SurfaceConfig::services`): an `ImageLoader` for `Image`
pixels and `Video` posters, a `MediaPlayer` for `Video` and `AudioPlayer`, a
text-focus hook to attach an on-screen `lv_keyboard`, a live-region
announcer, and an icon glyph mapper. Accessibility attributes (explicit
`@accessibility` over values inferred from visible text) are kept per view
and read with `a2ui_lvgl::accessibility_of(lv_obj_t*)`; LVGL itself has no
accessibility API.

### Images

An `ImageLoader` (`a2ui_lvgl/image_loader.h`) gets each validated URL with
the box size the `variant` asks for, and answers with anything
`lv_image_set_src` takes, now or later. Sizes follow the upstream
renderers (Flutter and Angular), from the theme's `Theme::image_*`: `icon`
is a 24 px square, `avatar` a 40 px circle and `header` a full-width band
200 px high. Every other variant shows the picture at its own size and
aspect ratio, never wider than the space it has: `smallFeature` at most
100 px wide, `largeFeature` at most 400 px high, `mediumFeature` (and no
variant) as it is. `fit` maps to LVGL's inner alignment and matters in the
fixed boxes (`fill` stretches, `contain`, `cover`, `none` centres at native
size, `scaleDown` is `contain` that never enlarges). Until the picture
arrives the box is a placeholder with an image mark (the fixed box for
`icon`, `avatar` and `header`, a 100 px square for `smallFeature`, otherwise
full width and 150 px high);
a refused URL or a failed load shows a broken-image mark.

`DataUrlImageLoader` decodes `data:` URLs (base64 or percent-encoded) with
LVGL's decoders: PNG (`LV_USE_LODEPNG`), baseline JPEG (`LV_USE_TJPGD` with
`LV_USE_FS_MEMFS`) and LVGL's own image binary. It decodes once, keeps the
pixels while the image is shown, and passes other URLs to the loader you
give it:

```cpp
static MyHttpLoader http;                          // yours: http(s) URLs
static a2ui_lvgl::DataUrlImageLoader images(&http);  // data: URLs, then `http`
config.services.image_loader = &images;
```

Pictures are capped at 512 KB encoded and 2048 x 2048 pixels (constructor
arguments). LVGL's software scaler leaves out the last half source pixel at
the right and bottom edges when it enlarges.

### Video and AudioPlayer

The library draws both components as the upstream renderers do: a `Video`
is a 16:9 frame showing its poster (through the `ImageLoader`, `cover` fit)
and then the frames you deliver; an `AudioPlayer` shows its description.
Both have a play/pause button, a progress bar and `0:12 / 1:35`. Playback
is yours, through a `MediaPlayer` (`a2ui_lvgl/media_player.h`):

```cpp
class MyPlayer : public a2ui_lvgl::MediaPlayer {
 public:
  a2ui::Ref<a2ui_lvgl::MediaSession> open(const a2ui_lvgl::MediaRequest& request,
                                          a2ui_lvgl::MediaStateListener on_state) override;
};
```

`open` returns a session (`play`, `pause`, and `seek` when `can_seek()`),
or null when the URL cannot be played. The session reports `MediaState`
(status, position, duration and, for a video, the current frame) through
`on_state` on the LVGL task. Dropping the session (the component unmounts or
its URL changes) must stop playback. The bar is draggable only when the
session can seek and the duration is known. `examples/media_surface` has a
complete demo player.

### Icons

Every name in the catalog's `Icon` enum is drawn from the Material Icons path
that the upstream Flutter renderer uses for it (Apache-2.0, see `NOTICE`),
as an alpha mask tinted with the text colour; a `{"svgPath": ...}` icon is
drawn the same way. A name with nothing to draw shows `help_outline`, as
upstream does. Masks are cached per surface and size. To use font glyphs
instead, set `services.icon_glyph` (`a2ui_lvgl::basic_icon_glyph` maps
names to `LV_SYMBOL_*`); names it returns null for are still drawn as
paths.

## Limitations

- `Video` and `AudioPlayer` have no decoder of their own: they play through
  the application's `MediaPlayer`, and without one show the poster or
  description above disabled controls. A `Video` frame box is always 16:9.
- `Image` shows a placeholder box sized by its variant until the
  application's `ImageLoader` delivers pixels; URLs are validated with the
  catalog's media URL rules first. `DataUrlImageLoader` decodes PNG,
  baseline JPEG (not progressive) and LVGL binaries; BMP, GIF, WebP and SVG
  need a loader of your own.
- `Text` renders a Markdown subset (headings, emphasis, code, lists,
  quotes, links as text, images as alt text, raw HTML as text). Bold, italic
  and code runs need the theme to provide those fonts; the built-in
  Montserrat fonts have none, so the markers are stripped and the run uses
  the body font ([Bold and italic](#bold-and-italic) shows how to add
  them). Variation selectors (`U+FE0E`, `U+FE0F`) are dropped, and
  `Theme::fallback` draws common arrows, stars, weather and punctuation
  symbols by default; glyphs outside both the theme's fonts and its fallback
  (most emoji, non-Latin scripts) show as boxes
  ([Missing glyphs and fallback fonts](#missing-glyphs-and-fallback-fonts)).
- `Icon` draws each catalog name from its Material Icons path. An
  `svgPath` icon is filled (nonzero rule, antialiased) from its 24 x 24 view
  box into a `Theme::icon_size` alpha mask (576 bytes at 24 px) and tinted
  with the text colour. Path data is drawn up to its first error; data with
  nothing to draw shows `help_outline`. Strokes and other SVG elements are not
  supported (the catalog has only path data).
- `DateTimeInput` uses `lv_calendar` and hour/minute rollers; ISO 8601
  zone designators are kept verbatim, never converted. `min` and `max`
  limit the picker: days outside the range are disabled, the month arrows
  stop at it, the rollers snap back into it and OK writes a value inside it.
  A bound limits only the parts the picker shows (a date bound the date, a
  time bound the time of day). Values set by the agent are not clamped; use
  checks to validate them.
- LVGL flex items cannot shrink, so a Row narrows its `Text` children
  itself after each layout pass: when the children overflow, each plain
  text gives up width in proportion to its natural width, down to its
  longest word, and breaks long words if even those do not fit. A Row also
  accounts for grown children's horizontal margins so they do not push the
  last child past the edge. Non-grown fixed children (buttons, small images,
  nested rows sized to their content) keep their width, and Markdown text
  with several blocks or fonts shares the free space with the other
  full-width children.
