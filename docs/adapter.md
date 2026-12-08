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
registry.add({"Video", "", [] { return std::make_unique<MyPosterView>(); }});
config.registry = &registry;
```

`MyPosterView` derives from `a2ui_lvgl::ComponentInstance`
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
pixels, a text-focus hook to attach an on-screen `lv_keyboard`, a live-region
announcer, and an icon glyph mapper. Accessibility attributes (explicit
`@accessibility` over values inferred from visible text) are kept per view
and read with `a2ui_lvgl::accessibility_of(lv_obj_t*)`; LVGL itself has no
accessibility API.

## Limitations

- `Video` and `AudioPlayer` render nothing (no media pipeline); register an
  implementation of your own to show a poster or a player.
- `Image` shows a placeholder box sized by its variant until the
  application's `ImageLoader` delivers pixels; URLs are validated with the
  catalog's media URL rules first.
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
- `Icon` maps names to `LV_SYMBOL_*` glyphs with ASCII stand-ins. An
  `svgPath` icon is filled (nonzero rule, antialiased) from its 24 x 24 view
  box into a `Theme::icon_size` alpha mask (576 bytes at 24 px) and tinted
  with the text colour. Path data is drawn up to its first error; data with
  nothing to draw shows a bullet. Strokes and other SVG elements are not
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
