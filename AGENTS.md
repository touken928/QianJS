# AGENTS.md — QianJS

## Build

```bash
cmake --preset=dev
cmake --build --preset=dev
ctest --preset=dev --output-on-failure
```

- **Submodules**: `asio`, `sdl3` (window/events). **NanoVG** (`third_party/nanovg`) and **Kontra.js** (`third_party/kontra/kontra.mjs`) are vendored in-repo.
- **MSVC unsupported** — use MinGW-w64 or Clang on Windows.
- All modules are always built; no profile/optional-module CMake switches.

## Architecture

```
qianjs_cli_run (src/cli/cli.cc)
  ├─ build / embed / run
  └─ Application::run_script / run_embedded (src/cli/app.cc)
       └─ RuntimeInstance (src/core/instance.cc)
            ├─ qjs::Engine + RuntimeContext (host)
            ├─ Scheduler (Asio io_context / steady_timer / thread_pool, rAF, defer)
            ├─ gfx::ImageStore + gfx::CanvasRegistry / PlatformCanvas (SDL3 + NanoVG)
            └─ modules::install_builtins (console, process, timers, fs, canvas, web, embedded 'kontra')
```

Native modules use `RuntimeInstance::current()` — **no** process-global UI/timer/defer state.

Plugins implement `qjs::IPlugin::install(qjs::Context&, qjs::Module&)`; QianJS installs all built-in plugins and Web globals in `qianjs::modules::install_builtins(engine)`.

## Lifecycle

`Created → Initialized → Running → Draining → Shutdown → Destroyed`

`shutdown()` order: bump **generation** → `canvases_->destroy_all()` → `images_->clear()` → reject tracked `qjs::Promise` (`PromiseRegistry`) → cancel timers / clear rAF & defer / stop+join Asio pool (`scheduler.shutdown(engine_)`). `qjs::Engine` is RAII and destroyed with `RuntimeInstance`.

## Unified event loop (`run_until_idle`)

Repeat until idle (no pending Asio/defer work, no pending `requestAnimationFrame`, no pending microtasks):

```
1. pump_and_dispatch(engine)   SDL3 events → onEvent handlers or pollEvents buffer
2. pump_async()                Asio poll + run_deferred (timers, fs → JS)
3. pump_microtasks()
4. flush_animation_frames()    requestAnimationFrame callbacks (~60Hz; unthrottled when QIANJS_NULL_UI=1)
5. pump_microtasks()
6. present_dirty()             NanoVG replay (including ImageStore textures) + SDL_GL_SwapWindow
```

## JS API & Kontra.js

- **`'kontra'`**: Embedded Kontra.js 10.0.2 ES module (`import { init, Sprite, GameLoop, ... } from 'kontra'`).
- **Auto-installed Web globals (`src/modules/web.cc`)**: `window`, `self`, `document` (`createElement('canvas')`, `querySelector`, `getElementById`, `body`, `activeElement`), `EventTarget`, `Image` (PNG/JPG/BMP/TGA/GIF via `stb_image` + `decodeImage`), `Audio` stub, `URL`, `fetch`, `localStorage`, `getComputedStyle`, `performance.now`, `requestAnimationFrame`, `cancelAnimationFrame`, `setTimeout`/`setInterval`, `console`.
- **`'canvas'`**: Standard Web Canvas 2D subset (`fillStyle`, `strokeStyle`, `lineWidth`, `font`, `globalAlpha`, `textAlign`, `textBaseline`, `imageSmoothingEnabled`, paths/transforms/text/`drawImage`, `onEvent`, `isKeyDown`).
- **`'timers'`**, **`'fs'`**, **`'process'`**, **`'console'`**: Standard host modules.
- Headless: `QIANJS_NULL_UI=1` (records draw commands; `present` no-ops GL).

## `src/qjs` (embedding layer)

Generic QuickJS C++ bindings — **not** Asio/SDL/QianJS lifecycle. QianJS links `qjs::qjs` only.

**Opaque boundary:** `src/qjs/include/qjs/*.h` must not include `quickjs.h` or mention `JSContext` / `JSValue` / `JSRuntime`. QianJS must not use `context().raw()` or raw QuickJS APIs; use `CallContext`, `Engine::call`, `ObjectBuilder` / `ArrayBuilder`, and `Promise::resolve(Value)` instead.

QuickJS C API is only used under `src/qjs/`.

## Code layout

| Path | Role |
|------|------|
| `src/qjs/*` | Internalized QuickJS C++ embedding layer (`qjs::qjs`) |
| `src/core/*` | `RuntimeInstance`, `Scheduler` (Asio + rAF + defer), `PromiseRegistry`, `Embed`, `RuntimeContext` |
| `src/gfx/*` | `DrawList`, `ImageStore` (`stb_image`), SDL3 `PlatformCanvas`/`CanvasRegistry`, SDL3→Web events |
| `src/modules/*` | Always-built JS modules (`console`, `process`, `timers`, `fs`, `canvas`, `web`, `builtins` resolver) |
| `src/cli/*` | `qianjs` executable, CLI dispatch, `Application`, `build`/`embed`/`run` commands |
| `third_party/kontra/kontra.mjs` | Embedded Kontra.js 10.0.2 ES module |
| `tests/*` | `qianjs_tests` mirroring `src/{qjs,core,cli,modules}` |
