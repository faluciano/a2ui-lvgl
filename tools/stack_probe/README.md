# Stack and heap probe

An ESP-IDF project that measures how much stack and internal RAM the A2UI
libraries use. It produced the figures in
[docs/porting.md](../../docs/porting.md#memory-on-esp-idf).

Each scenario runs in its own FreeRTOS task, 128 KB on chips with PSRAM and
48 KB without. When the task finishes, the probe prints the peak stack it
used, the heap the scenario kept (free heap before minus after) and the free
internal heap:

| Scenario | What it does |
|---|---|
| `catalog` | Loads the basic catalog with `basic_catalog::load()` and creates the `MessageProcessor` |
| `coffee` | Processes and renders the coffee order card from `examples/basic_surface` |
| `s25-proc`, `s25-rend` | Processes, then renders, a 25-level component tree |
| `s50-proc`, `s50-rend` | The same at the default depth limits: a 50-level tree, a data model nested to the message depth limit, and a check nested to the function call limit |
| `input` | Types three values into the 50-level card's TextField |

The stress messages are `main/stress25.json` and `main/stress50.json`, made by
`gen_stress.py` (its docstring has the commands). Without PSRAM the probe
skips them: they do not fit next to the coffee card, and running out of memory
aborts.

The catalog is compact when `CONFIG_A2UI_COMPACT_CATALOG` is set, as
`sdkconfig.defaults.esp32c3` does. To compare with the loading code of 0.1.0,
choose "Catalog::from_json(*spec::parsed()), as in 0.1.0" in menuconfig,
"A2UI stack probe".

## Run it in QEMU

Install Espressif's QEMU once, then build and run:

```sh
python "$IDF_PATH/tools/idf_tools.py" install qemu-xtensa qemu-riscv32
. "$IDF_PATH/export.sh"
cd tools/stack_probe
idf.py set-target esp32s3
idf.py build qemu monitor
```

Quit the monitor with `Ctrl+]` once it prints `PROBE-DONE`. QEMU emulates the
ESP32-S3 with octal PSRAM and the ESP32-C3, which has no PSRAM.

## Run it on a board

```sh
idf.py set-target esp32p4      # or esp32s3
idf.py -p PORT flash monitor
```

The target's `sdkconfig.defaults.<target>` turns on PSRAM. No display is
needed. A board may need more settings than the target's defaults:
`sdkconfig.board.crowpanel_p4` holds those of the Elecrow CrowPanel Advanced
7" (ESP32-P4 silicon before v3, 360 MHz, hex-mode PSRAM at 200 MHz):

```sh
idf.py -DIDF_TARGET=esp32p4 \
  -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.board.crowpanel_p4" build
```

To measure other stress messages, generate a pair with `gen_stress.py` (the
surface ids must stay `stress25` and `stress50`) and pass their directory
with `-DPROBE_STRESS_DIR=<dir>`. The function call figures in
docs/porting.md came from two pairs:

```sh
# One-level cards whose check nests 5 calls (s25) and 21 calls (s50):
./gen_stress.py <dir>/stress25.json 1 0 4 stress25
./gen_stress.py <dir>/stress50.json 1 0 20 stress50
# The deep cards with a 21-call check:
./gen_stress.py <deep>/stress25.json 25 46 20 stress25
./gen_stress.py <deep>/stress50.json 50 46 20 stress50

idf.py -DPROBE_STRESS_DIR=<dir> build    # add the board's SDKCONFIG_DEFAULTS as above
```

## Output

ESP32-P4 board (CrowPanel Advanced 7", chip rev v1.3), ESP-IDF v6.0.3,
catalog parsed into RAM:

```
PROBE-START internal heap free 588839, Json catalog
PROBE-STACK catalog  used   6460 of 131072 bytes; heap kept +149624; internal heap free 457395, min 425364
PROBE-STACK coffee   used   8488 of 131072 bytes; heap kept  +78460; internal heap free 457307, min 425276
PROBE-STACK s25-proc used  13660 of 131072 bytes; heap kept  +33344; internal heap free 457307, min 425276
PROBE-STACK s25-rend used  20172 of 131072 bytes; heap kept +112724; internal heap free 457219, min 425188
PROBE-STACK s50-proc used  23260 of 131072 bytes; heap kept  +58864; internal heap free 457219, min 425188
PROBE-STACK s50-rend used  35772 of 131072 bytes; heap kept +243032; internal heap free 457131, min 425100
PROBE-STACK input    used  35596 of 131072 bytes; heap kept    +848; internal heap free 457131, min 425100
PROBE-DONE ok
```

With the compact catalog the `catalog` line reads `used 6616 ... heap kept
+16556`, and every other line stays within 20 bytes. With one-level cards
whose checks nest 5 calls (`s25`) and 21 calls (`s50`), generated with
`gen_stress.py <f> 1 0 4` and `<f> 1 0 20`:

```
PROBE-STACK s25-proc used  10056 of 131072 bytes; heap kept   +4120; internal heap free 457307, min 425276
PROBE-STACK s25-rend used   8248 of 131072 bytes; heap kept  +11580; internal heap free 457219, min 425188
PROBE-STACK s50-proc used  15176 of 131072 bytes; heap kept   +7128; internal heap free 457219, min 425188
PROBE-STACK s50-rend used  21304 of 131072 bytes; heap kept  +14536; internal heap free 457131, min 425100
PROBE-STACK input    used  22584 of 131072 bytes; heap kept    +360; internal heap free 457131, min 425100
```

ESP32-S3 in QEMU, ESP-IDF v6.0.3, catalog parsed into RAM:

```
PROBE-START internal heap free 381115, Json catalog
PROBE-STACK catalog  used   6904 of 131072 bytes; heap kept +149608; internal heap free 249671, min 217640
PROBE-STACK coffee   used   9336 of 131072 bytes; heap kept  +78148; internal heap free 249671, min 217640
PROBE-STACK s25-proc used  14044 of 131072 bytes; heap kept  +33344; internal heap free 249671, min 217640
PROBE-STACK s25-rend used  20268 of 131072 bytes; heap kept +112580; internal heap free 249671, min 217640
PROBE-STACK s50-proc used  23644 of 131072 bytes; heap kept  +58864; internal heap free 249671, min 217640
PROBE-STACK s50-rend used  35660 of 131072 bytes; heap kept +242900; internal heap free 249671, min 217640
PROBE-STACK input    used  35244 of 131072 bytes; heap kept    +848; internal heap free 249671, min 217640
PROBE-DONE ok
```

ESP32-C3 in QEMU, compact catalog:

```
PROBE-START internal heap free 316456, compact catalog
PROBE-STACK catalog  used   6644 of 49152 bytes; heap kept  +16536; internal heap free 250576, min 249476
PROBE-STACK coffee   used   8524 of 49152 bytes; heap kept  +78568; internal heap free 172008, min 171096
PROBE-SKIP stress scenarios: no PSRAM
PROBE-DONE ok
```

With the 0.1.0 loading code the ESP32-C3 kept 225468 bytes for the catalog
and could not start the coffee scenario; with `basic_catalog::load(false)` it
kept 149952 bytes and ran out of memory rendering the card.

The free internal heap is read inside each task, while its stack is still
allocated; the minimum is the lowest point since boot. On the ESP32-S3 it
stays flat because, with the probe's settings, the libraries' own
allocations go to PSRAM (see below).

`PROBE-ERROR` lines name a scenario that failed. The probe stops there.

The probe sets `CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL=0` so that the 128 KB
task stacks fit, so its heap figures show where allocations go with that
setting, not with the example's. Run it after changing the libraries'
recursion, or to check the figures on new hardware.
