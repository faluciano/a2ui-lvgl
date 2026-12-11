<img src="assets/icon.svg" width="64" height="64" alt="">

# a2ui-lvgl

[![CI](https://github.com/faluciano/a2ui-lvgl/actions/workflows/ci.yml/badge.svg)](https://github.com/faluciano/a2ui-lvgl/actions/workflows/ci.yml)
[![License](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)
![A2UI v1.0](https://img.shields.io/badge/A2UI-v1.0-4f46e5.svg)
![LVGL 9.6](https://img.shields.io/badge/LVGL-9.6-4f46e5.svg)

An [A2UI](https://github.com/a2ui-project/a2ui) v1.0 renderer for
[LVGL](https://lvgl.io) on microcontrollers. An AI agent describes a screen in
JSON, and an ESP32 draws it with native LVGL widgets and sends the user's
actions back. The firmware stays the same whatever the agent shows.

<p>
  <img src="docs/images/cards/restaurant-card.png" width="240" alt="Restaurant card with a photo">
  <img src="docs/images/cards/product-card.png" width="240" alt="Product card with a photo and an Add to Cart button">
  <img src="docs/images/cards/sports-player.png" width="240" alt="Sports player card with a photo and stats">
  <img src="docs/images/cards/track-list-dark.png" width="240" alt="Track list with album art, dark theme">
</p>

*Upstream A2UI example cards as a 240 px wide screen draws them (the last
one in the dark theme), with the photos the examples link to. These are host
renders of the adapter, pixel for pixel what a device draws. The
[gallery](docs/gallery.md) has every upstream example on 240 x 320 to
1024 x 600 screens; screenshots from an ESP32-P4 board are in
[docs/porting.md](docs/porting.md#time-and-memory-per-card-on-the-esp32-p4).*

## Status

**Pre-release (0.3.0).** It runs on an ESP32-P4 board. Everything is also <!-- x-release-please-version -->
tested on a Linux host against the upstream A2UI test suites, and the device
build is compile-checked for four chips. Other chips and displays have not
been tried yet; please
[report what you find](https://github.com/faluciano/a2ui-lvgl/issues).

| Check | Result |
|---|---|
| A2UI core conformance (v1.0 cases) | 730 pass, 0 fail, 1 documented exception |
| A2UI framework adapter conformance | 36 of 36 |
| Unit tests | 113, plus 383 LVGL adapter checks |
| ESP-IDF v6.0 builds | ESP32, ESP32-S3, ESP32-C3, ESP32-P4, no warnings |

The conformance suites pass both with catalogs parsed into RAM and with the
compact catalog described under [Memory](#memory). Details, including what
is skipped and why, are in [docs/conformance.md](docs/conformance.md).

## What you get

- **`a2ui_core`**: the protocol in portable C++17, with no UI dependency. It
  handles messages, the data model, catalogs and schema validation, data
  binding, the 14 standard functions, and function calls between device and
  agent. Number, currency and date formatting are built in for 16 locales, so
  the device needs no ICU.
- **`a2ui_lvgl`**: all 18 components of the A2UI basic catalog as LVGL 9
  widgets, a theme, and hooks for images, media playback, an on-screen
  keyboard and accessibility. All 59 catalog icons are drawn from Material
  Icons paths, with no font needed. `DataUrlImageLoader` shows PNG and JPEG
  pictures sent inline as `data:` URLs. You can replace any component with
  your own widget.
- **`examples/basic_surface`**: an ESP-IDF app for SPI displays (ST7789,
  ILI9341) or no display at all.
- **`examples/agent_surface`**: the same over Wi-Fi, talking to a sample agent
  (`sample_agent.py`) that you run on your computer. Its WebSocket transport
  (`a2ui_transport_ws`, with reconnects) is a component you can copy.
- **`examples/media_surface`**: upstream example cards with photos, a
  `Video` and an `AudioPlayer` playing on an ESP32-P4 or ESP32-S3, through a
  demo player that shows how to connect your own decoder.

Both libraries build without exceptions or RTTI and run on a single thread,
the LVGL task.

## Try it without hardware

You need `git`, `make`, a C++17 compiler and [uv](https://docs.astral.sh/uv/)
(used to convert the upstream YAML test suites).

```sh
git clone --recurse-submodules --shallow-submodules https://github.com/faluciano/a2ui-lvgl.git
cd a2ui-lvgl
make test      # unit tests and the upstream conformance suites
make renders   # draws every upstream example into build/renders/*.png
build/host/render_sample my_surface.json out.png --size 320x240 --dark
make e2e       # a host renderer against the sample WebSocket agent
```

`render_sample` takes any file of A2UI v1.0 messages, so you can check what
your agent's output looks like before you flash anything.

To click and type as well, build the SDL desktop simulator. It needs SDL2
(`libsdl2-dev` on Debian and Ubuntu; tried on Linux and macOS; CI runs it headless on both):

```sh
make simulator
build/sim/a2ui_simulator my_surface.json --size 320x240 --dark
```

It opens a window with the surface. Every message for the agent (actions,
function calls, errors) is printed to stdout as one JSON object per line.
With `--stdin`, each line on stdin is a further message from the agent, so
you can connect it to an agent process with two pipes. For scripted runs
without a display, use `--exit-after MS`, `--click X,Y`, `--type TEXT` and
`--screenshot out.png` with `SDL_VIDEODRIVER=dummy`.

## Talk to an agent

`examples/agent_surface` joins Wi-Fi, connects to an agent over a WebSocket,
draws what it sends and sends the user's actions back. To try it, run the
sample agent on your computer, then build the example:

```sh
uv run examples/agent_surface/sample_agent.py   # prints ws://<your address>:8765
cd examples/agent_surface
idf.py set-target esp32s3                       # or esp32p4
idf.py menuconfig   # "A2UI agent surface example": Wi-Fi, agent URI, display
idf.py build flash monitor
```

The sample agent answers with fixed rules and shows where a language model
would go. [docs/transport.md](docs/transport.md) covers the transport, the
frames on the wire and what happens when the connection drops. It builds for
the ESP32-S3 and ESP32-P4 and passes the host end-to-end test, but has not
run on a board yet.

## Use it on an ESP32

Build the example (ESP-IDF 6.0; see [Requirements](#requirements)):

```sh
cd examples/basic_surface
idf.py set-target esp32s3
idf.py menuconfig   # "A2UI basic surface example": display, controller, pins
idf.py build flash monitor
```

To use the libraries in your own project, add them from the
[ESP Component Registry](https://components.espressif.com/components/faluciano/a2ui_lvgl):

<!-- x-release-please-start-version -->
```sh
idf.py add-dependency "faluciano/a2ui_lvgl^0.3.0"
```
<!-- x-release-please-end -->

That also brings in `a2ui_core` and LVGL. To track this repository instead,
use a git dependency in `main/idf_component.yml`:

```yaml
dependencies:
  faluciano/a2ui_lvgl:
    git: https://github.com/faluciano/a2ui-lvgl.git
    path: components/a2ui_lvgl
    version: main
```

Then, from the LVGL task:

```cpp
#include "a2ui/basic_catalog.h"
#include "a2ui/message_processor.h"
#include "a2ui_lvgl/a2ui_lvgl.h"

// The standard catalog, with its functions. Compact (schemas in flash) when
// CONFIG_A2UI_COMPACT_CATALOG is set; see Memory below.
auto catalog = a2ui::basic_catalog::load().value();

// Every message for the agent goes out through your transport.
a2ui::MessageProcessorOptions options;
options.forward_actions = true;  // include the user's actions
options.outbound_listener = [](const a2ui::Json& message) {
  send_to_agent(message.dump());
};
a2ui::MessageProcessor processor({catalog}, std::move(options));

// Feed each message that arrives from the agent.
processor.process_text(json_from_agent);

// Draw a surface once the agent has created it.
a2ui_lvgl::SurfaceConfig config;
config.registry = &a2ui_lvgl::basic_registry();
a2ui_lvgl::Surface view(*processor.model().get_surface("main"),
                        lv_screen_active(), config);

for (;;) {
  processor.tick(esp_timer_get_time() / 1000);  // agent call timeouts
  lv_timer_handler();
}
```

[docs/adapter.md](docs/adapter.md) covers the adapter in full: custom
components, the theme, the image loader and the other hooks.

### What you provide

- **The connection to the agent.** The library takes and returns JSON text.
  WebSocket, HTTP streaming, MQTT, BLE or a serial port all work. For a
  WebSocket on ESP-IDF, the example's `a2ui_transport_ws` component does it
  for you; see [docs/transport.md](docs/transport.md).
- **An image loader**, if you want `Image` components to show pixels from
  the network or storage. `DataUrlImageLoader` covers inline `data:` URLs and
  hands every other URL to yours.
- **A media player**, if you want `Video` and `AudioPlayer` to play: the
  library draws the poster, the controls and the time, and asks your
  `MediaPlayer` for the frames and the sound.
- **Fonts**, if you want bold, italic or glyphs beyond the built-in Montserrat.

## Use it with plain CMake

Outside ESP-IDF, add the repository and link the targets. `a2ui::lvgl` is
defined when an `lvgl` target exists first.

```cmake
add_subdirectory(third_party/lvgl)        # your LVGL 9.6, with your lv_conf.h
add_subdirectory(third_party/a2ui-lvgl)
target_link_libraries(app PRIVATE a2ui::core a2ui::lvgl)
```

The core alone (`a2ui::core`) has no dependencies, so it also suits a renderer
for a different UI toolkit. [docs/porting.md](docs/porting.md) lists what a
new platform needs.

## Requirements

| | |
|---|---|
| A2UI | v1.0 messages and the v1.0 basic catalog. v0.8 and v0.9 are not supported. |
| LVGL | 9.6 or later |
| ESP-IDF | 6.0 (tested with v6.0.3). 5.4 and 5.5 are untested. |
| Compiler | C++17 (GCC or Clang) |
| Flash | About 1 MB for the example image; use a 1.5 MB or larger app partition |
| RAM | See below |

### Memory

Measured on an Elecrow CrowPanel Advanced 7" (ESP32-P4 rev v1.3 at 360 MHz,
hex-mode PSRAM at 200 MHz, EK79007 1024x600 panel at 56 Hz), and in
Espressif's QEMU emulation of the ESP32-S3 and ESP32-C3, which agree to
within 1 KB. Other boards have not been measured.

| What | Heap | Stack |
|---|---|---|
| Basic catalog, compact (schemas in flash) | about 17 KB | 7 KB |
| Basic catalog, parsed into RAM | about 150 KB | 7 KB |
| A typical card, with its LVGL widgets | about 80 KB | 9 KB |
| A message at the default depth limits | | 36 KB |

On that board, a typical card takes 20 to 40 ms to process and 30 to 60 ms
to build, and a change to its data model reaches the panel in about 20 ms.
Full-screen redraws of three cards run at 14 to 28 fps with LVGL's software
renderer. [`tools/board_bench`](tools/board_bench/README.md) measures this;
supporting another panel takes one file behind its `panel.h`, and it also
runs headless on any board for the per-card figures.

`a2ui::basic_catalog::load()` loads the catalog either way. The **compact
catalog** keeps the catalog's JSON schemas in flash as constant tables (44 KB)
and validates against them in place; set `CONFIG_A2UI_COMPACT_CATALOG`
(menuconfig, "A2UI core") or call `load(true)`. Validation gives the same
results. With it an ESP32-C3 renders the coffee-order card with about 170 KB
of heap to spare. Deeply nested cards, such as the 25-level stress test, still
do not fit on an ESP32-C3: processing a message briefly needs far more heap
than the result keeps.

On an ESP32-S3 or ESP32-P4 with PSRAM either catalog works. Nearly every
allocation is small, so ESP-IDF puts it in internal RAM first unless you
change `CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL`.
[docs/porting.md](docs/porting.md#memory-on-esp-idf) explains the compact
catalog, how to keep the libraries in PSRAM and how much stack to give the
A2UI task.

## Limitations

- `Video` and `AudioPlayer` play only through a `MediaPlayer` you provide
  (the library has no video or audio decoder). Without one they show the
  poster or description above disabled controls.
- `Image` shows a placeholder until a loader delivers pixels.
  `DataUrlImageLoader` decodes PNG and baseline JPEG; BMP, GIF and SVG
  pictures need your own loader.
- The built-in fonts have no bold or italic, and only a small built-in
  symbol fallback (arrows, stars, weather, common punctuation) rather than
  full emoji or non-Latin scripts. Bold, italic and custom fallback fonts
  work once you add them; see
  [docs/adapter.md](docs/adapter.md#bold-and-italic).
- A regular expression with an unanchored lookahead, such as `(?=.*x)`, takes
  time proportional to the square of the input length (inputs are capped at
  4,096 characters).

The full list is in [docs/adapter.md](docs/adapter.md#limitations).

## Roadmap

1. Measure memory and frame rates on more boards (so far only the ESP32-P4).
2. Run the WebSocket example (`examples/agent_surface`) on a board.
3. Fit deeper cards on chips without PSRAM: the compact catalog fits the
   basic catalog, but a 25-level card still runs out of heap on an ESP32-C3.

## Contributing

Bug reports, board test results and pull requests are welcome. Start with
[CONTRIBUTING.md](CONTRIBUTING.md). To report a security problem, see
[SECURITY.md](SECURITY.md).

## Repository layout

| Path | Contents |
|---|---|
| `components/a2ui_core` | Protocol core. No dependencies. |
| `components/a2ui_lvgl` | LVGL adapter. Depends on `a2ui_core` and LVGL. |
| `examples/basic_surface` | ESP-IDF example app with a built-in surface. |
| `examples/agent_surface` | ESP-IDF example app that talks to an agent over Wi-Fi, its WebSocket transport component, and the sample agent. |
| `examples/media_surface` | ESP-IDF example app: three surfaces with photos, Video and AudioPlayer, and a demo media player. |
| `test/` | Unit tests, the conformance harness, the LVGL adapter tests and the end-to-end test. `test/images/` holds every test picture and says what each is for. |
| `tools/` | Host renderer, desktop simulator, table generators and build scripts. |
| `docs/` | Adapter guide, transport, porting notes, conformance details. |
| `third_party/a2ui` | Upstream A2UI (submodule): specification, catalogs, conformance suites. |
| `third_party/lvgl` | LVGL v9.6.0 (submodule), used only for host builds. |

## License

Apache License 2.0. See [LICENSE](LICENSE) and [NOTICE](NOTICE).

A2UI is a project of Google LLC and the A2UI authors. LVGL is a project of
LVGL Kft. This is an independent community project, not affiliated with or
endorsed by either.
