# Board bench

An ESP-IDF project that renders every upstream basic catalog example
(`third_party/a2ui/catalogs/basic/v1/examples`, 43 cards) on a real display,
three to a screen, and reports what each one costs. It produced the frame
time and per-card figures in [docs/porting.md](../../docs/porting.md), and
the board screenshots.

For each card it prints the parse, process and build times, the widgets
created and the heap kept. For each screen it prints the first frame, the
full-screen redraw time, and with `countdown-timer` on screen, the time for
one `updateDataModel` change to reach the panel. At the end it prints the
peak stack of the task that did all of it, and the free heap; the last two
screens repeat the first two in the dark theme, so their free heap shows
whether anything leaked.

## Displays

"A2UI board bench" → "Display" in menuconfig chooses where LVGL draws:

- **Headless** (the default) renders into a RAM buffer and drops the pixels,
  so the bench builds and runs on any target, 1024x600 unless you change it.
  It prints the per-card times, heap, stack and screenshots, but no frame
  times: without a panel they would only measure drawing into RAM. CI builds
  it this way for the ESP32-P4 and ESP32-S3.
- **CrowPanel Advanced 7"** (`main/panel_crowpanel_p4.c`): the Elecrow board
  (ESP32-P4, EK79007, 1024x600 MIPI-DSI) that produced the published figures.
  `sdkconfig.board.crowpanel_p4` selects it, with the board's chip revision,
  PSRAM and clock settings; the EK79007 driver is fetched only then.

Another panel is one more file behind `main/panel.h`: implement
`bench_panel_init()`, which starts the LVGL port and returns the display, and
`bench_panel_is_real()`, then add a choice for it in `main/Kconfig.projbuild`
and `main/CMakeLists.txt`.

## Run it

```sh
git submodule update --init third_party/a2ui
. "$IDF_PATH/export.sh"
cd tools/board_bench
idf.py -DIDF_TARGET=esp32p4 \
  -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.board.crowpanel_p4" build
idf.py -p PORT flash monitor | tee bench.log
./shots.py bench.log shots/       # PNG screenshots and the BENCH- lines
```

For headless, leave out `-DSDKCONFIG_DEFAULTS` (any target).

It prints `BENCH-DONE` when finished. Screenshots go over the console as
run-length encoded RGB565 in base64, about 10 to 30 seconds each at 115200
baud; turn them off in menuconfig ("A2UI board bench") for timings only.

`sdkconfig.board.crowpanel_p4` holds what that board needs: ESP32-P4
silicon before v3, 360 MHz, hex-mode PSRAM at 200 MHz. The tool's own
defaults follow `examples/basic_surface`, including
`CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL=4096`, so the heap figures show where
a card's allocations land with the example's settings.
