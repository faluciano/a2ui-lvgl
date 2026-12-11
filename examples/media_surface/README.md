# Media surface example

Three A2UI surfaces side by side on an ESP32 display, as an app would show
several cards:

- **trailer**: a `Video` of the trailer the upstream `movie-card` example
  links to, with that card's poster;
- **gallery-podcast-episode**: the upstream `podcast-episode` example, with
  its `AudioPlayer`;
- **gallery-recipe-card**: the upstream `recipe-card` example (`Image`,
  `Tabs`, `Icon`).

The photos travel inside the messages as `data:` URLs and are decoded on the
device by `DataUrlImageLoader`, so the example needs no network. A demo
`MediaPlayer` ([`main/demo_player.cpp`](main/demo_player.cpp)) plays the
Video and the AudioPlayer with test frames (colour bars and a position bar),
which runs the whole playback path without a video decoder. Use it as the
model for your own player.

![The example on the ESP32-P4 board, playing](../../docs/images/media-surface-playing.png)

*Screenshot from the CrowPanel Advanced 7" (ESP32-P4, 1024 x 600), four
seconds after pressing play.*

The messages are [`main/media_demo.json`](main/media_demo.json), written by
[`make_demo.py`](make_demo.py) from the upstream examples
(`uv run --with pillow examples/media_surface/make_demo.py`).

## Build and flash

It needs PSRAM: ESP32-P4 or ESP32-S3. On the Elecrow CrowPanel Advanced 7"
(ESP32-P4, 1024 x 600 MIPI-DSI):

```sh
cd examples/media_surface
idf.py -DIDF_TARGET=esp32p4 \
  -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.board.crowpanel_p4" build
idf.py -p PORT flash monitor | tee media.log
```

Without `-DSDKCONFIG_DEFAULTS` it draws into a RAM buffer instead of a
panel (any board with PSRAM) and still prints its screenshots. The panel
drivers are `tools/board_bench`'s; see [its README](../../tools/board_bench/README.md)
for the board settings.

## What it does

1. Builds the three surfaces, decoding the photos, and prints how long that
   took, how much memory it kept, and the state of each image and player
   (`MEDIA-BUILD`, `MEDIA-HEAP`, `MEDIA-IMAGE`, `MEDIA-PLAYER`).
2. Prints a screenshot (`media-1-ready`), presses play on the Video and the
   AudioPlayer as a tap would, and four seconds later prints a second one
   (`media-2-playing`).
3. Prints the task's peak stack and the heap (`MEDIA-STACK`, `MEDIA-HEAP`)
   and `MEDIA-DONE`, then keeps playing, restarting each player when it
   ends.

Turn the screenshots into PNG files with:

```sh
python3 ../../tools/board_bench/shots.py media.log shots/
```

Each takes 10 to 30 seconds at 115200 baud; turn them off with
`CONFIG_MEDIA_SCREENSHOTS`.

## On the CrowPanel (ESP32-P4)

| | |
| --- | --- |
| Process the messages (3 surfaces, 55 KB of JSON) | 79 ms |
| Build the surfaces (decodes 3 photos, PNG and JPEG) | 217 ms |
| First frame | 125 ms |
| Media task stack used | 10.4 KB of 32 KB |
| App size | 1.21 MB |

This example keeps LVGL's default allocator, so widgets and decoded
pictures take internal RAM (about 280 KB here); an app short of internal RAM
routes LVGL's allocations to PSRAM, as
[docs/porting.md](../../docs/porting.md) describes.

## Connecting a real player

`DemoMediaPlayer::open` returns a session that an `lv_timer` advances. A real
player does the same with its decoder: open the URL, call `on_state` with
`Ready` and the duration, then on each decoded frame call it with `Playing`,
the position and the frame (an `lv_image_dsc_t` it keeps valid until the next
one). Stop everything when the session is destroyed. Audio-only players
report positions and no frames. See
[docs/adapter.md](../../docs/adapter.md#video-and-audioplayer).
