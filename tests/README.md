# 测试目录（对齐 `src/`）

| `tests/` 路径 | 对应 `src/` | 说明 |
|---------------|-------------|------|
| `qjs/` | `src/qjs/` | QuickJS C++ 封装层单元测试（`JsEngine.*`） |
| `core/` | `src/core/` | `embed_test.cc`、`context_test.cc` |
| `cli/` | `src/cli/` | `cli_test.cc`（`qianjs_cli_run()` 命令路由与退出码） |
| `modules/` | `src/modules/` | `console`、`process`、`timers`、`fs`、`canvas`、`web`、`kontra` 单元测试 |

在 **`tests/CMakeLists.txt`** 的 `QIANJS_TEST_SOURCES` 中登记新文件。

```bash
cmake --preset=dev
cmake --build --preset=dev
ctest --preset=dev --output-on-failure
```
