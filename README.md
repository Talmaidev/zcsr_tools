# zcsr_tools

Version: 1.0.0 (internal). The `main` branch is the canonical history; no release tag is currently published.

`zcsr_tools` is the **game-essential popular toolchain** (a developer tool
layer), not a product entry, not a window host, and not the UI component
manager. It contains reusable domain-agnostic tools, one domain pack, and the
offline asset pipeline. The runtime host owns the OS window and main loop; the
editor workspace owns authoring UI; `UIM` owns the smallest essential core
mainstream components and presets (including basic geometry presets). Tools
consume UIM presets and engine APIs rather than duplicating their identities,
defaults, or formulas.

This README uses these words with exactly one meaning:

- **game-essential popular toolchain**: reusable non-product tools that a game
  or editor may link for common production work (pathfinding, flow fields,
  spatial queries, profiling, debug draw, offline asset preparation).
- **domain pack**: code for one game family, for example tower defense.
- **asset pipeline**: offline recipe-to-runtime artifact preparation; it is
  not a runtime renderer and not a second preset catalog.
- **2.5D workspace reference**: a fixed demonstration of floor, wall and box
  geometry. It is not a general scene authoring system and owns no scene
  document, commands or serialization layer.

## common/

Reusable tool code. A game links only the targets it uses; a tool target does
not force another tool target.

- `zcsr_game_two_dimensional`: 2D point, grid, board coordinate and caller-owned
  occupancy view.
- `zcsr_pathfinding`: graph A*/Dijkstra path solving and grid-specialized A*
  with caller-owned workspace and output buffers.
- `zcsr_rng`: deterministic xorshift32 numbers with caller-owned state.
- `zcsr_flow_field`: uniform-cost grid integration/flow field with caller-owned
  cost, distance, queue and direction storage.
- `zcsr_spatial_grid`: uniform-grid broadphase for caller-owned AABBs, with
  point and AABB candidate queries; it does not decide collisions or targets.
- `zcsr_bench`: CPU/GPU/custom sample series and p50/p95/p99 report.
- `zcsr_profiler`: fixed-window FPS, counters and p95 HUD.
- `zcsr_debug_overlay`: developer-only standalone debug view. It is not loaded
  into the product runtime and never becomes a second product window. Windows
  (GDI) and macOS (Cocoa) provide a backend; Linux/Wayland has no overlay
  backend in v1, so render and pointer hooks are no-ops there.
- `zcsr_debug_draw`: debug primitive command buffer.
- `zcsr_workspace_2d5`: fixed 2.5D light workspace reference. It is not scene
  authoring and it is not linked by the editor today. Its demo module consumes
  the runtime shell host together with the engine Light2D/renderer targets; it
  is built and tested in this repository but is not exported by the `zcsr_tools`
  install package, because those link-time dependencies are resolved by the
  host process that links the module.
- `zcsr_asset_pipeline`: game-agnostic offline asset pipeline. It parses
  compiled reanim definitions, composes layers from recipe data, bakes GIF
  sources into strips, packs strips into atlas pages, and converts external 3D
  models (OBJ/glTF/GLB) into the engine minimal mesh format `*.zcmesh` via
  `mesh_convert.py` (geometry + normal + UV only; materials, textures, skins,
  animations and Draco-compressed meshes are rejected or ignored). It is a
  tool module, not a runtime renderer; the consuming game supplies recipes,
  paths and manifest headers.

Constraint: no `tower_defense`, `pvz`, `plant`, `zombie`, `sun` or other domain
instance names in `common/`; no dependency on `tower_defense/`.

## tower_defense/

塔防大类必备功能，只放所有塔防游戏会重复实现的调度原语；不包装公共 2D，也不依赖公共 2D 才能使用。

- `zcsr_tower_defense`：固定容量波次生成调度、lane 限制。

约束：不出现 `pvz`、`plant`、`zombie`、`sun` 等实例名词；不读取 PVZ 数据、美术或数值。卡片经济、阳光消费、冷却、特殊技能、flag/boss 事件属于 game 内独立管理，不进工具层。

## 消费方式

- 新塔防游戏：按需同时链接 `zcsr_tower_defense` 和 `zcsr_game_two_dimensional`；两个模块独立，不强制一条链，也不互相包装。
- 新非塔防游戏：只链接需要的 `common` 工具，不引入塔防层。
- 调用方：网格坐标、占用与格子中心由 `zcsr_game_two_dimensional` 提供；lane 限制调用 `zcsr_tower_defense_lane_clamp`，波次调度调用 `zcsr_tower_defense_wave_schedule`。工具层不复制调用方产品的格子除法、占用检查或波次循环。

`tests/check_layer_boundary.cmake` 会在 CTest 中检查目录边界，防止后续把实例逻辑塞回通用层。`zcsr_bench` 只负责采样和 p50/p95/p99 报表，不是发布性能结论；跨引擎对比必须使用同一热机、同分辨率、同资产的单一控制变量表。

## Build

Requirements: C17 and CMake. `zcsr_tools` alone configures with CMake 3.16;
when the engine/runtime sibling checkouts are brought into this build, the
engine repository itself requires CMake 3.21+, so an integrated build needs
CMake 3.21 or newer.

The tool layer maintains only the current mainstream baseline: Windows 10+,
macOS 15+, Android 13+ (API 33+), Linux 2026 / SteamOS current PC baseline. The
first-party tool code carries no compatibility gate for older systems.

### Dependencies

- Engine repository (`zero-coupling-signal-router`): renderer, Light2D, input,
  sprite and contract headers, consumed through its CMake targets.
- Runtime repository (`zcsr_runtime`): the 2.5D workspace reference compiles
  against the runtime shell ABI header; the runtime process hosts its module
  callbacks.

The top level defaults `ZCSR_ENGINE_DIR` and `ZCSR_RUNTIME_DIR` to sibling
checkouts and derives the matching `*_INCLUDE` paths from them; override a
checkout layout with `-DZCSR_ENGINE_DIR=<path>` or `-DZCSR_RUNTIME_DIR=<path>`.
No UIM source or header is compiled into the tools build.

### Configure, build and test

The build tree must stay outside the source tree; configure refuses in-repo
builds so the checkout stays free of build output.

```sh
cmake -S zcsr_tools -B <out-of-tree-build> -DCMAKE_BUILD_TYPE=Release
cmake --build <out-of-tree-build> --parallel
ctest --test-dir <out-of-tree-build> --output-on-failure
```

CTest runs the C contract/module tests and the offline asset pipeline Python
tests. The pipeline tests use the Python 3 standard library only; when no
Python3 interpreter is found, that CTest entry is recorded as an explicit
SKIP instead of being counted as a pass.

## License

本项目按 GNU Affero General Public License v3.0（AGPL-3.0）授权，完整许可证文本见仓库根目录 `LICENSE`。版权行：Copyright (C) 2026 Talmaidev。
