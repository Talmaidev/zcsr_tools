# zcsr_tools

Version: 1.0.0 (internal). The `main` branch is the canonical history; no release tag is currently published.

`zcsr_tools` is the **game-essential popular toolchain** (a developer tool
layer), not a product entry, not a window host, and not the UI component
manager. It contains reusable domain-agnostic tools, one domain pack, and the
offline asset pipeline. The runtime host owns the OS window and main loop; the
editor workspace owns authoring UI; UI components and presets live outside the
tool layer. Tools consume engine APIs and the runtime shell ABI rather than
duplicating their identities, defaults, or formulas.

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
- `zcsr_pathfinding`: graph A*/Dijkstra pathfinding and grid-specialized A*
  with caller-owned workspace and output buffers.
- `zcsr_rng`: deterministic xorshift32 numbers with caller-owned state.
- `zcsr_flow_field`: uniform-cost grid integration/flow field with caller-owned
  cost, distance, queue and direction storage.
- `zcsr_spatial_grid`: uniform-grid broadphase for caller-owned AABBs, with
  point and AABB candidate queries; it does not decide collisions or targets.
- `zcsr_input_map`: platform-neutral key-to-Command-ID binding table with a
  scope stack, conflict resolution and stable text serialization; outputs a
  Command ID or a structured rejection with diagnostics.
- `zcsr_wheel_select`: fixed-capacity radial-menu / emote-wheel state machine
  for sector highlight, commit and cancel; sector layout and drawing stay on
  the UIM side.
- `zcsr_bench`: wall-clock frame timing plus caller-filled per-frame series
  (CPU submit, GPU timer, …) and p50/p95/p99 report; the module does not time
  the GPU itself.
- `zcsr_profiler`: fixed-window FPS, counters and p95 HUD.
- `zcsr_debug_overlay`: developer-only standalone debug view. It is not loaded
  into the product runtime and never becomes a second product window. Backends
  follow the repository CMake branches: Win32/GDI on Windows, Cocoa on Apple,
  and no overlay backend on Linux/Wayland in v1, where render and pointer hooks
  are no-ops. Per-system build and verification status is recorded in the
  engine platform matrix referenced below.
- `zcsr_debug_draw`: debug primitive command buffer.
- `zcsr_workspace_2d5`: fixed 2.5D light workspace reference. It is not scene
  authoring and it is not linked by the editor today. The `workspace_2d5_host`
  CTest links the demo archive against the real engine targets and drives the
  host-independent module initializer, public API surface and module wiring; the
  test supplies a fixed shell mouse hook. The GL-backed init, frame and shutdown
  entry points still require the runtime host with a live native window surface. The target is not
  exported by the `zcsr_tools` install package.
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

## Integration

- 新塔防游戏：按需同时链接 `zcsr_tower_defense` 和 `zcsr_game_two_dimensional`；两个模块独立，不强制一条链，也不互相包装。
- 新非塔防游戏：只链接需要的 `common` 工具，不引入塔防层。
- 调用方：网格坐标、占用与格子中心由 `zcsr_game_two_dimensional` 提供；lane 限制调用 `zcsr_tower_defense_lane_clamp`；波次状态保存在调用方持有的 `zcsr_tower_defense_wave_schedule` 结构中，依次调用 `zcsr_tower_defense_wave_schedule_initialize`、`zcsr_tower_defense_wave_schedule_add_wave`、`zcsr_tower_defense_wave_schedule_reset`、`zcsr_tower_defense_wave_schedule_step_seconds` 与 `zcsr_tower_defense_wave_schedule_is_complete`。工具层不复制调用方产品的格子除法、占用检查或波次循环。

`tests/check_layer_boundary.cmake` 会在 CTest 中检查目录边界，防止后续把实例逻辑塞回通用层。`zcsr_bench` 只负责墙钟帧计时、调用方填入系列采样的汇总和 p50/p95/p99 报表，不内置 GPU 计时，也不是发布性能结论；跨引擎对比必须使用同一次 `warm-up run`、同分辨率、同资产的单一控制变量表。

## Offline mesh conversion

`mesh_convert.py` converts an OBJ/glTF/GLB mesh to the engine minimal mesh
format. Run it from the checkout with `common` on `PYTHONPATH`:

```sh
PYTHONPATH=common python3 -m zcsr_asset_pipeline.mesh_convert model.obj \
  -o build/model.zcmesh --preview build/model.png --size 256
```

`--preview` writes a best-effort software-rasterized preview PNG and `--size`
sets its square canvas (default 256); the preview does not affect the baked
`.zcmesh`.

## Build

Requirements: C17 and CMake. This build brings the engine repository in as a
subdirectory; the engine requires CMake 3.21+, so the configured build needs
CMake 3.21 or newer. The tools' own `CMakeLists.txt` files declare a file-level
minimum of 3.16, but that does not lower the integrated requirement.

The tool layer maintains only the current mainstream baseline: Windows 10+,
macOS 15+, Android 13+ (API 33+), Linux 2026 / SteamOS current PC baseline.
This repository ships no Android target, NDK build or CI, and the tool code
carries no compatibility gate for older systems. Per-system backends,
dependencies, verification evidence and unverified items are recorded in the
single engine repository matrix:
`zero-coupling-signal-router/docs/PLATFORM_VERIFICATION.md`. This repository's
CI includes Linux and macOS jobs; a real build and run on each system is
evidenced by that CI job and on-device verification, not by the Windows-side
checkout.

### Dependencies

- Engine repository (`zero-coupling-signal-router`): renderer, `zcsr_light2d`,
  input, sprite and contract headers, consumed through its CMake targets.
- Runtime repository (`zcsr_runtime`): the 2.5D workspace reference compiles
  against the runtime shell ABI header; the runtime process hosts its module
  callbacks.

The top level defaults `ZCSR_ENGINE_DIR` and `ZCSR_RUNTIME_DIR` to sibling
checkouts and derives the matching `*_INCLUDE` paths from them; override a
checkout layout with `-DZCSR_ENGINE_DIR=<path>` or `-DZCSR_RUNTIME_DIR=<path>`.

### Workspace build entry

The canonical way to build a multi-repo checkout is the meta-repo entry script,
run from the workspace root:

```sh
sh tools/zcsr_build.sh --only tools
```

`--only` accepts `engine`, `UIM`, `runtime`, `editor`, `tools`, or `all`;
`--build-root` and `--config` are optional. The script reads `components.json`
for the fixed dependency order and defaults to an out-of-tree build under the
system temporary directory. The entry is the POSIX sh script; on Windows, run
it through Git Bash, MSYS2, WSL, or another available POSIX shell. The sh
entry is the only workspace build entry.

A standalone configure keeps the build tree outside the source tree; configure
refuses in-repo builds so the checkout stays free of build output. The agreed
layout is `<build-root>/<repo>/<preset>`; the default build root derived from
the checkout is `<checkout-parent>/build/zcsr`.

CTest runs the C contract/module tests and the offline asset pipeline Python
tests. The pipeline tests use the Python 3 standard library only; when no
Python3 interpreter is found, that CTest entry is recorded as an explicit
SKIP instead of being counted as a pass.

## Domain packs

- `card/zcsr_card`：卡牌区域/牌堆、抽牌/洗牌/调度、堆叠与出牌提交。
- `competitive_3d/zcsr_competitive_3d`：对局/回合、队伍槽位、复活倒计时、比分与占领区状态。
- `open_world/zcsr_open_world_{quest,dialogue,inventory,party,interaction}`：任务、对话图、背包、队伍与交互筛选。
- `tower_defense/zcsr_tower_defense`：波次、放置合法性、索敌策略、路径进度、升级/出售。
- `tests/check_layer_boundary.cmake` 检查领域包之间不互相 include、不依赖 UIM，并禁止 PVZ 专有词泄漏到通用包。

## License

本项目按 GNU Affero General Public License v3.0（AGPL-3.0）授权，完整许可证文本见仓库根目录 `LICENSE`。版权行：Copyright (C) 2026 Talmaidev。
