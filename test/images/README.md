# Test pictures

Every picture the tests and render fixtures use is here, and each one has one
job. They are drawn by [`tools/gen_test_images.py`](../../tools/gen_test_images.py),
which also writes everything made from them; change the script, not the files:

```sh
uv run --with pillow tools/gen_test_images.py
```

| File | Size | Used by | Why it looks like this |
| --- | --- | --- | --- |
| `fit-chart.png` | 320 x 160 | `test/lvgl/renders/media-images.json` | Four coloured quadrants and a centred circle, so each Image `fit` is plain to see in a fixed box: `fill` turns the circle into an oval, `contain` and `scaleDown` leave bands, `cover` cuts off the edges, `none` shows the middle at native size. |
| `fit-chart-20x10.png` | 20 x 10 | `test/lvgl/smoke_test.cpp` (`test_image_fit_and_states`) | The same chart, small enough that the pixel test can say which colour every screen pixel must be under `fill`, `contain` and `none`. No outline, so the quadrants are flat colour up to the circle. |
| `poster-16x9.jpg` | 320 x 180 | `media-players.json` | The chart at 16:9 as a baseline JPEG: as a Video poster (cover in a 16:9 frame) all of it shows, and it exercises the JPEG path of `DataUrlImageLoader`. |
| `avatar.png` | 64 x 64 | `media-images.json` | A head and shoulders, for the `avatar` (round) and `icon` variants. |
| `pixels-4x2.png` | 4 x 2 | `test_data_url_loader` | Top row red, green, blue, white; bottom row black, yellow, cyan, magenta. The test checks each decoded pixel. |
| `pixels-4x2.bmp` | 4 x 2 | `test_data_url_loader` | The same pixels as a BMP, which the loader must refuse: LVGL has no decoder for BMP held in memory. |
| `pixels-16x8.jpg` | 16 x 8 | `test_data_url_loader` | Left 8 x 8 block red, right blue: whole JPEG blocks of one colour, so the colours survive compression and the test can check them. |

The small pictures reach the C++ tests as `data:` URLs in the generated
[`test/lvgl/test_images.h`](../lvgl/test_images.h), together with the colours they hold.

Not from here: the [gallery](../../docs/gallery.md) and
`examples/media_surface` show the upstream A2UI examples with the photos those
examples link to (`tools/gallery.py` fetches them), and the example's Video
frames are colour bars drawn by its demo player (`main/demo_player.cpp`).
