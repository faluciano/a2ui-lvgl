# Changelog

This project follows [Semantic Versioning](https://semver.org). Until 1.0.0,
minor versions may change the API.

## [0.3.0](https://github.com/faluciano/a2ui-lvgl/compare/v0.2.1...v0.3.0) (2026-12-11)


### Features

* **a2ui_lvgl:** Image, Video, AudioPlayer and Icon as the upstream renderers draw them ([77791f6](https://github.com/faluciano/a2ui-lvgl/commit/77791f675e053385abd5ea4ff7e9492e8ce9ba55))
* **examples:** media_surface, upstream cards with photos and playback on a board ([deeed15](https://github.com/faluciano/a2ui-lvgl/commit/deeed15eeced4dd378f382d7fed0847e8f0516e2))
* Image, Video, AudioPlayer and Icon as upstream draws them, media example, ESP32 screen gallery ([ea0fd34](https://github.com/faluciano/a2ui-lvgl/commit/ea0fd3444e9ef12a55b9c4f736385e730a951231))


### Bug Fixes

* **a2ui_lvgl:** include only LVGL's image decoder private header; Ref in the player test ([1c951b7](https://github.com/faluciano/a2ui-lvgl/commit/1c951b7bd3032c34f8344316c0b65ca21fccd067))
* **a2ui_lvgl:** treat non-finite Slider bounds as absent ([2deb079](https://github.com/faluciano/a2ui-lvgl/commit/2deb079733614c096464c334d71e2d0aef5b1a31))

## [0.2.1](https://github.com/faluciano/a2ui-lvgl/compare/v0.2.0...v0.2.1) (2026-12-10)

### Bug Fixes

* `Row` no longer clips its last child on narrow cards ([#16](https://github.com/faluciano/a2ui-lvgl/issues/16), [#18](https://github.com/faluciano/a2ui-lvgl/pull/18)): `fit_row_children` accounts for grown children's horizontal margins (which LVGL's flex layout omits from its grow budget) and breaks long words when even the children's longest words exceed the row width.
* Missing glyphs in `Text` no longer draw as boxes for common symbols ([#17](https://github.com/faluciano/a2ui-lvgl/issues/17), [#18](https://github.com/faluciano/a2ui-lvgl/pull/18)): `Text` drops invisible variation selectors (`U+FE0E`, `U+FE0F`), and `Theme::fallback` defaults to `symbol_fallback_font()`, a built-in vector fallback (arrows, stars, weather, dashes, quotes, checkmarks, middle dot, math signs) chained by `Surface` at each theme font's size. Documented in `docs/adapter.md`.

### Documentation & Tools

* Memory, stack and timing figures measured on an ESP32-P4 board (Elecrow CrowPanel Advanced 7") in `docs/porting.md` and the README, with board screenshots ([#15](https://github.com/faluciano/a2ui-lvgl/pull/15)). The stack figures replace the host estimate for nested function calls: each call beyond 5 costs about 820 bytes on the ESP32-P4, and a check is evaluated outside the tree recursion, so the 40 KB task stack covers every default limit, 21-call checks included.
* `tools/board_bench`: draws all 43 upstream examples on a board's display and prints per-card times, heap, frame times, peak stack and screenshots. Headless by default (any target, no frame times); the CrowPanel's panel driver is selected by its `sdkconfig.board.crowpanel_p4`. CI builds it headless for the ESP32-P4 and ESP32-S3.
* `tools/stack_probe` takes other stress messages with `-DPROBE_STRESS_DIR=<dir>`, and both tools have the CrowPanel's settings (`sdkconfig.board.crowpanel_p4`).

### Continuous Integration

* automate releases with release-please ([#19](https://github.com/faluciano/a2ui-lvgl/issues/19)) ([a09c76b](https://github.com/faluciano/a2ui-lvgl/commit/a09c76b50110e45ddb74bedab17c01f27d6168d0))

## 0.2.0

Tracks upstream A2UI at 642b3e0b (0.1.0 tracked 58379ad4).

- A `callRendererFunction` holds every call it evaluates to the agent's
  caller boundary, not just the call it names (upstream #4336). A `@call`
  nested in `callFunction.args` that is `rendererOnly`, or needs user
  activation when there is none, fails the request with
  `INVALID_FUNCTION_CALL` before any argument runs; a `${...}` template
  call is checked when it is evaluated, also while the function runs, and
  that error wins over an earlier one in the same template. `agentOnly`
  functions may now run inside the request. Arguments nested more than
  1000 levels fail with `EXECUTION_ERROR`. New
  `DataContext::set_agent_caller()` and
  `function_errors::agent_boundary_*()`.
- `numeric`, `formatNumber`, `formatCurrency` and `pluralize` read a
  numeric string in `value` (upstream #4577): a `TextField` bound to the
  same path writes what the user typed as a string. Only a plain decimal
  after trimming counts; empty, `Infinity`, `NaN`, hex and `1_000` are not
  numbers, so `numeric` is invalid, the formatters return `""` and
  `pluralize` takes `other` (also for `null`, which took `zero` before).
  Calls the renderer runs itself accept a string `value` for these four
  functions; calls routed to the agent keep the declared schema. New
  `FunctionApi::numeric_string_value`, set by
  `basic_catalog::bind_functions()`, and a third parameter of
  `Catalog::bind_function()`.
- A local call whose arguments do not match its schema fails with an
  `ErrorKind::Expression` error, as in the Python core (was
  `ErrorKind::Validation`; the code is still `EXPRESSION_ERROR`).
- Function and argument names in `${...}` expressions must be UAX 31
  identifiers (upstream #4448): `${a-b()}`, `${a.b()}`, `${f(1x: 2)}` and
  `${f(: 2)}` are parse errors. `@` system functions are unchanged.
- Function calls may nest as deeply as the message nesting limit (50)
  allows, about 21 calls in one check (upstream #4296). The fixed limit of
  5 is gone, with `kMaxFunctionCallDepth`. Evaluating deeper calls costs
  stack, so the new `ValidationConfig::max_call_depth` restores a limit;
  docs/porting.md suggests 5 for devices that take messages from agents
  they do not control.

- `make simulator-smoke` (`tools/simulator/smoke.sh`) runs the simulator
  headless on coffee-order, clicks "Add to cart" and checks for the action,
  a screenshot and no errors. CI runs it on Linux (apt `libsdl2-dev`) and
  macOS (Homebrew `sdl2`).
- Function calls the renderer runs itself accept `null` arguments, as the
  Swift core does (`DataContext.areLocalArgumentsValid`, upstream #3741). A
  data binding whose path has no value yet resolves to `null`; the argument
  check rejected that against `type: number` or `string` and reported
  `EXPRESSION_ERROR "the arguments do not match its schema"`, which a
  transport forwards to the agent. Every upstream example that sends its
  data model after its components (coffee-order, login-form and others) did
  this on its first render. Null now passes for each argument and,
  recursively, for the properties and items of argument values; other
  values are checked as before. Calls routed to the agent and
  `callRendererFunction` keep the strict check, as in Swift. New
  `SchemaValidateOptions::accept_null_properties`; `validate_function_args`
  takes an `ArgsCheck`.
- The packed tables of the compact catalog are linked only when a compact
  catalog is loaded (`Catalog::from_packed`, `load(true)`, or `load()` with
  `CONFIG_A2UI_COMPACT_CATALOG`). Before, `Catalog::schema_registry()`
  referred to them for every catalog and `load()` chose its path at run
  time, so a firmware with the option off still linked up to 44 KB of
  them. On the ESP32-P4, `liba2ui_core.a` `.rodata`: `basic_surface`
  (`load()`) 103,271 B to 59,297 B, all three tables; `agent_surface`
  (`Catalog::from_json`) 86,587 B to 59,325 B, the common types and the
  string pool. `load(bool)` still links both paths.
- `MessageProcessor::add_catalog()` adds a catalog after construction
  (upstream #3304). Surfaces created afterwards can use it, renderer
  function calls resolve it and `get_renderer_capabilities()` lists it.
  Surfaces created earlier keep the catalogs they were created with, so a
  component on one of them that names the new catalog fails with a catalog
  error. Adding an id the processor already holds is an error.
- A component's `catalogId` now resolves only against the catalogs its
  surface holds, as upstream does.
- A property declared as an inline union of a literal type with
  `DataBinding` or `FunctionCall` (for example
  `oneOf: [{type: boolean}, DataBinding, FunctionCall]`) now coerces to that
  type, as a `DynamicBoolean` does. Before, a bound ValidationResult came
  back as an object instead of `false` (upstream #4251).
- The conformance harness supports `addCatalogPaths` steps and finds the
  v0.9.1 fixtures at their new upstream location.
- Long `Text` in a `Row` wraps. LVGL flex items cannot shrink, so after each
  layout pass a Row narrows its text children when they overflow, in
  proportion to their natural width and never below their longest word.
- `Icon` draws `svgPath` names: the path (M, L, H, V, C, S, Q, T, A, Z) is
  filled into an antialiased alpha mask on the 24 x 24 view box and tinted
  with the text colour. No LVGL vector backend is needed. New
  `Theme::icon_size` (default 24).
- `DateTimeInput` enforces `min` and `max` in the picker: out-of-range days
  are disabled, the month arrows stop at the range, the time rollers snap
  back into it, and OK writes a value inside it.
- `a2ui_core`: the JSON Schema `format`s `date`, `time` and `date-time`
  now assert, as ISO 8601 dates, times of day and the two joined by `T`.
  The basic catalog tells `DateTimeInput` `min`/`max` values apart with a
  `oneOf` of these formats; as annotations all three matched, so every
  component with a literal `min` or `max` was rejected as "matches more than
  one schema". Other formats are still not checked.
- docs/adapter.md shows how to add bold and italic fonts to the theme.
- `make renders` also renders the adapter fixtures in `test/lvgl/renders`.
- `tools/simulator`: an SDL desktop simulator (`make simulator`). It shows
  A2UI v1.0 surfaces from a message file in a window you can click and type
  in, prints every message for the agent to stdout as JSON lines, and with
  `--stdin` reads further agent messages from stdin, one per line. It has
  `--size` and `--dark` like `render_sample`, plus `--exit-after`, `--click`,
  `--type` and `--screenshot` for scripted runs without a display
  (`SDL_VIDEODRIVER=dummy`). It needs SDL2; `make` and `make test` do not.
- `examples/agent_surface`: joins Wi-Fi (through `esp_wifi_remote` on the
  ESP32-P4), connects to an agent over a WebSocket and draws its surface.
  Built for the ESP32-S3 and ESP32-P4; not yet run on a board.
- `a2ui_transport_ws`, the example's WebSocket transport component, on
  `esp_websocket_client`. It queues what arrives for the LVGL task, sends the
  user's actions back with the data model when a surface asks for it, and
  reconnects. Each connection is a new session: the old surfaces are deleted
  and their data model is offered to the agent. It lives in the example, not
  in `components/`, and is not on the ESP Component Registry. See
  [docs/transport.md](docs/transport.md).
- `examples/agent_surface/sample_agent.py`: a WebSocket agent in Python, run
  with `uv run`. It sends the upstream coffee-order example and answers "Add to
  cart" and "Purchase" with data model updates.
- `make e2e`: a host build of the transport's session code connects to the
  sample agent, renders, presses buttons, reconnects, and checks each step.
- **Compact basic catalog for chips without PSRAM.** `Catalog::from_packed()`
  loads a catalog from a `PackedDocument`: the JSON document flattened into
  constant tables that stay in flash (`a2ui/schema_node.h`). The validator
  reads the schemas in place, so only the component and function summaries
  use the heap. `spec::packed()` has the basic catalog and the common types in
  this form, generated with the text by `tools/embed_spec_documents.py`. On
  the ESP32-C3 (QEMU) loading the basic catalog keeps 16.5 KB of heap instead
  of 225 KB, and the coffee-order card now renders with about 170 KB to
  spare. The packed tables add 44 KB of flash. Validation gives the same
  results: `make test` runs the core and adapter conformance suites a second
  time with every catalog packed, and they pass (672 and 36).
- `basic_catalog::load()` loads the basic catalog and binds its functions.
  It is compact when `CONFIG_A2UI_COMPACT_CATALOG` is set (new Kconfig menu
  "A2UI core"; off by default) or with `load(true)`. The example turns it on
  for the ESP32 and the ESP32-C3.
- `Catalog::from_json(Json&&)` takes the document instead of copying it.
  `basic_catalog::load(false)` parses the catalog into a temporary and moves
  it in, so nothing keeps a second copy: 150 KB instead of 225 KB on the
  ESP32-C3. That is still too much for the coffee-order card there.
- **API changes.** Schemas are read through `a2ui::SchemaNode`, a view of a
  `Json` value or of a packed node; a `const Json&` converts to one.
  `validate_schema()` and `coerce_validation_results()` take a `SchemaNode`,
  and `SchemaRegistry::PointerResolver` returns one (a resolver returning
  `const Json*` still compiles). `SchemaRegistry::resolve_pointer()` returns a
  `SchemaNode` instead of `const Json*`. In a compact catalog
  `ComponentApi::schema`, `FunctionApi::schema`, `args_schema`, `description`
  and `Catalog::source()` are undefined; `schema_node()`,
  `args_schema_node()` and `source_node()` work with both kinds of catalog.
- Reading schemas through `SchemaNode` costs some stack in shallow paths:
  on the ESP32-S3, loading the catalog peaks at 6.9 KB (was 5.4 KB) and the
  coffee-order card at 9.3 KB (was 8.6 KB). The figures for deep messages
  are unchanged (within 0.2 KB).
- `make heap-report` counts the heap the basic catalog and a card use on the
  host, for each way of loading the catalog.
- `tools/stack_probe` also prints the heap each scenario keeps, uses 48 KB
  task stacks on chips without PSRAM so that it runs on the ESP32-C3 (and
  skips the stress cards there), and can load the catalog the 0.1.0 way for
  comparison (menuconfig "A2UI stack probe").

## 0.1.0

First public release. Runs on an ESP32-P4 board.

- `a2ui_core`: A2UI v1.0 messages, data model, catalogs with JSON Schema
  validation, expressions, the 14 basic catalog functions, node resolution,
  and function calls between renderer and agent.
- `a2ui_lvgl`: the 18 basic catalog components on LVGL 9.6, with a theme,
  custom component registry, image loader hook and accessibility attributes.
- `examples/basic_surface` for ESP32, ESP32-S3, ESP32-C3 and ESP32-P4.
- Host test suite running the upstream A2UI conformance cases.

From the first hardware report (ESP32-P4):

- Shared ownership now uses `a2ui::Ref<T>` (`a2ui/ref.h`) instead of
  `std::shared_ptr`. On the ESP32-S2 and the RISC-V chips, ESP-IDF's
  libstdc++ gave every `std::shared_ptr` a FreeRTOS mutex in internal RAM;
  showing one typical card created 422 of them (about 40 KB), and one card
  could exhaust internal RAM. The same card now creates one. **API change:**
  `NodePtr`, `CatalogPtr`, `spec::parsed()`, `SchemaRegistry::add()` and
  `MessageProcessorOptions::adapters` use `a2ui::Ref`. Code that uses these
  aliases or `auto` compiles unchanged. `ImageLoader::load()` and
  `Surface::resource()` keep `std::shared_ptr<void>`.
- `make test` fails if `std::shared_ptr` comes back into `components/`.
- Measured memory and stack figures in the README and in
  [docs/porting.md](docs/porting.md#memory-on-esp-idf), with how to keep the
  libraries in PSRAM and how much stack a task needs. The earlier README
  estimates were too low.
- `tools/stack_probe`: an ESP-IDF project that measures those stack figures
  in QEMU or on a board. CI builds it with the example.
