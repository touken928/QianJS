<h1 align="center">QianJS</h1>

<p align="center">
  <strong>轻量、可嵌入的 JavaScript 运行时：支持 ES 模块与字节码运行、脚本编译与独立可执行文件打包，内置 <code>console</code>、<code>process</code>、<code>timers</code>、<code>fs</code>、标准 <code>canvas</code>（Canvas 2D）、Web 兼容层及 <code>kontra</code>（Kontra.js 10.0.2）。</strong>
</p>

---

## 快速开始

### 1) 克隆

```bash
git clone --recurse-submodules https://github.com/touken928/qianjs.git
cd qianjs
```

若克隆时未带子模块：

```bash
git submodule update --init --recursive
```

### 2) 构建与测试

```bash
cmake --preset=dev
cmake --build --preset=dev
ctest --preset=dev --output-on-failure
```

可执行文件路径为 `build/bin/qianjs`。首次配置需联网以通过 FetchContent 拉取 QuickJS 与 GoogleTest。

### 3) 使用 Kontra.js（内置）

```javascript
import { init, Sprite, GameLoop } from 'kontra';

const { canvas } = init();
const sprite = Sprite({ x: 100, y: 100, width: 32, height: 32, color: '#38bdf8', dx: 2 });

const loop = GameLoop({
  update() {
    sprite.update();
    if (sprite.x > canvas.width) sprite.x = -sprite.width;
  },
  render() {
    sprite.render();
  },
});

loop.start();
```

```bash
qianjs run examples/breakout.js
```

无头运行（CI / 无显示器）：

```bash
QIANJS_NULL_UI=1 ./build/bin/qianjs run examples/breakout.js 128
```

---

## 命令行用法

```bash
qianjs help

qianjs run main.js                # 运行 ES 模块
qianjs run app.qbc                # 运行字节码
qianjs run main.js arg1 arg2      # 透传脚本参数（process.argv）

qianjs build main.js              # 输出 ./dist/main.qbc
qianjs embed dist/main.qbc        # 生成可独立运行的可执行文件副本
```

---

## 内置模块与 Web 兼容

运行时初始化时会自动注册全部内置模块并在 `globalThis` 上安装浏览器全局兼容层：

- **`kontra`**：内置 [Kontra.js 10.0.2](https://straker.github.io/kontra/)（`init`、`Sprite`、`SpriteSheet`、`GameLoop`、`Vector`、`Pool`、`Quadtree`、`Text`、`Scene`、`TileEngine`、`initKeys`/`keyPressed`、`initPointer`、`loadImage`/`loadData`、`setStoreItem`/`getStoreItem` 等）。
- **全局 Web API**：`window`、`self`、`document`（`createElement('canvas')`、`querySelector`、`getElementById`）、`EventTarget`、`Image`（`stb_image` 解码 PNG/JPG/BMP/TGA/GIF + `drawImage`）、`Audio` stub、`URL`、`fetch`、`localStorage`、`performance.now`、`requestAnimationFrame`/`cancelAnimationFrame`、`setTimeout`/`setInterval`、`console`。
- **原生模块**：`console`、`process`、`timers`、`fs`（异步 `Promise` + `fs.sync`）、`canvas`（标准 Canvas 2D 子集）、`web`。

---

## 仓库结构

| 路径 | 说明 |
|------|------|
| `src/qjs/` | 内置 QuickJS C++ 封装层（`qjs::qjs`） |
| `src/core/` | `RuntimeInstance`、Asio 调度器（定时器 / rAF / 线程池）、Promise 跟踪、字节码嵌入 |
| `src/gfx/` | SDL3 窗口/事件映射、NanoVG 渲染命令队列、`ImageStore`（`stb_image`） |
| `src/modules/` | 全量内置 JS 模块（`console`、`process`、`timers`、`fs`、`canvas`、`web`、`builtins`） |
| `src/cli/` | CLI 入口、`Application` 与 `build`/`embed`/`run` 命令 |
| `third_party/` | `asio`（子模块）、`sdl3`（子模块）、`nanovg`、`kontra/kontra.mjs` |
| `examples/` | `breakout.js`（Kontra.js 打砖块游戏）、`windows.js`（原生多窗口示例） |
| `tests/` | `qianjs_tests`（目录布局对齐 `src/`：`qjs/`、`core/`、`cli/`、`modules/`） |

---

## 许可证

QianJS 原创代码采用 [GNU General Public License v3.0](https://www.gnu.org/licenses/gpl-3.0.html)（全文见 [`LICENSE`](LICENSE)）。第三方依赖各自保留原有许可证（QuickJS、Asio、SDL3、NanoVG、Kontra.js）。
