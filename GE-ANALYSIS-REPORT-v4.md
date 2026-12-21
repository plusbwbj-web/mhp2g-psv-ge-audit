# MHP2G PS Vita GE 图形链分析（第四版，三条 DS 子线程）

日期：2026-12-21 21:35（Asia/Shanghai）  
状态：DeepSeek Harness 第四轮：三条 DS 子线程（耗时、图形链/565、GE 类型/PC 命令流）全部合入；Codex 独立复核待完成。全程只读，未修改代码、未操作 PSV。

> **第五次口径校正（2026-12-21 23:2x，子线程 23f71a09 逐帧复核；覆盖第二版相关数值）：**
> - `[lanes]` 六样本（196.334/143.073、wait 167.254、issue 5.587、indexed 499.2、bytes 807,851）对应 1701–1899 内 **1728/1760/1792/1824/1856/1888** 六帧（不含 1696），六帧均为 **detail=1**；六帧 `[perf]` 均值 **ge 266.997 / draw 227.288 / tex 1.781 / proj 0.416**。本报告第二版用的 light/全窗口均值 260.793/227.101/1.777/0.422 与它们不是同一帧集。
> - 因此 `260.793−167.254−5.587=87.952` 混用了 light GE 与六样本 wait/issue；同帧为 `266.997−167.254−5.587=94.156`；六样本主线程有效约 **99.74 ms**（不是 93.539），同帧 owner+worker CPU 约 **439.15 ms**（不是 432.946）；对旧全帧 271.357 的差约 +167.79 ms（不是 +161.589）。wait/issue/worker 三项归属不变。
> - `565.2` 是全窗口、`499.2` 是六帧 indexed、`66.0` 是全窗口 legacy 偏移；`565.2=499.2+66` 只是量级关系，不是同一窗口精确加和；`807,851 B` 也是六帧均值。
> - 补充报告 `outputs/GE图形链分析-补充报告.md` 的 §2.0 另记录子线程 23f71a09 的“完整跨度解码”重大线索：2.16R 8,519 draw span 387,335、2,111 稀疏 draw 357,392 vs 13,063 actual（约 96% 浪费），1.79 sparse gather 43,006/约 44.9 ms；尚未直接计时，按重大线索/待验证处理。

> **第二版修正（覆盖第一版相关结论）：**
> - 2.16R `[perf] ge` 260.793ms 是主线程 GE 执行的 CPU 时间，**不是 GPU 时间**：167.254ms 主线程等待 worker + 5.587ms GXM issue + 87.952ms 主线程其余。
> - `[perf] draw` 227.101ms 含 167.254ms wait + 5.587ms issue + 54.260ms 其他；**不是 GXM 提交时间**。565.2 submits 的 GXM issue 只有 5.587ms。
> - 两路 worker 的 339.407ms 是独立线程 CPU 时间，不包含在 260.793ms 内；2.16R 的主线程+worker CPU 等效约 432.946ms。
> - **第一版“GPU/present 约 15–20ms 是不可避免图形工作”撤回。** present 15.215ms 是 display/GPU wait/swap，GXM BENCH 在 12–2048 三角形都停在约 16.68ms/60Hz；GPU 真实 vertex/raster/texture 工时尚未单独测量。**真正不可避免的 GPU 工作量未知**。
> - **第一版“2.16R 的 GE 额外约 292.3ms”需区分口径。** 相对旧 1.93/1.91M GE 的**墙钟额外开销**是 **120.155/112.081ms（占 260.793ms 的 46.1%/43.0%）**；432.946−140.638=292.308ms 是**CPU-time 额外**（worker 339.407 + 主线程 93.539 − 旧 GE 140.638），不是 GE 墙钟差值。旧 1.93 的 140.638/271.357ms 是“当前已知最快同游戏实现”，不是理论下界。
> - **2.15R 已经启用 IndexBatch + 单路 worker + GPU WVP**；2.16R 新增的是双路 OrderedLanes + 页内矩阵缓存 + 计量。2.15R 的 GE（light 417.550ms）比 2.14R CPU 参考（light 408.881ms）还略慢；2.16R 的 260.793ms 是双路+矩阵缓存+计量的合并结果，现有日志没有把 156.757ms 的改善在双路/矩阵缓存之间精确分摊。
> - 2.14R/2.15R 的 light GE 为 408.881/417.550ms（此前引用的 413.691/418.083 是全帧均值）；2.16R light GE 260.793ms（全帧 261.522ms）。
>
> **第三版（合入图形链/565 子线程）：**
> - **8,519 = 1 个 clear + 8,518 个 content 的 GE PRIM→DrawCall**；全 1,989 帧 `sceGeListEnQueue` 仅 3,978 次（约 2 次/帧）。8,519 不是 API/list 数，也不是常驻对象数；`GeState` 复用 `DrawCall` 对象。
> - **565.2 = 499.2 个 `IndexBatch` flush + 66.0 个 legacy/non-indexed submit**；不是 565 个唯一状态。`Issue` 的 5.587ms 只覆盖 499.2 个 indexed 提交；66 个 legacy 提交的 GXM 调用未单独计时，`Issue` 不能代表全部 565.2 的 GXM API 时间。
> - 1.93/1.91M/2.14R 每帧都约 8,519 calls、19,544 triangles、147 submits；2.15R 起 8,519 calls、19,522 triangles、565 submits。**8,519 和三角形没增加，唯一大幅变化是分批粒度。** 原因是 raw/GPU WVP 路径把 4×4 transform 放进 `IndexBatch` Key，世界/视图/投影/视口变化必须拆批；不是 2.16R 双 worker 引入。旧 1.93 是 CPU 投影，屏幕空间顶点可跨矩阵合批，所以只有 147。
> - **2.15R 单 worker 已 565 提交**；2.15R detailed draw 380.872ms，2.16R 双 worker 降到 227.101ms（−153.771ms）；2.15→2.16 的 GE 改善主要来自第二 worker，不是 GXM 提交量或 GE 解析。2.16R 的 IndexBatch 页内矩阵缓存也有贡献，现有日志未把两者精确分摊。
> - 2.14R/2.15R 报告数字为 199 帧（含 1800/1801 抓帧），2.16R 为 197 帧；197 帧同口径 light：2.14R **474.738**、2.15R **481.444**、2.16R **325.826**。2.14R/2.15R 的 draw/tex 报告值是全帧平均，不能与 2.16R detailed draw 227.101 直接比较；2.15R detailed draw 是 **380.872**。
> - GE 类型可得数据：1.83/1.93 PC 固定 RTC 帧 1800 为 8,453 条带、55 个非带（51 indexed+4 非 indexed）、11 个 through；6,397 indexed（其中 6,346 strip）/2,111 非 indexed（其中 2,107 strip）。2.16R 日志没有 PRIM subtype 计数；纹理 key 重算约 108 次/帧；无 matrix/state/texture opcode 计数。第三条子线程已确认：**现有日志/PC 数据无法给出逐 opcode（texture/matrix/state/transfer）精确计数，也无法给出 565 的逐 Key 分布；需要新增只读计数器或保留 DrawCall 流重放（本轮不改代码，未做）。**
>
> **第四版（合入 GE 类型/PC 子线程）：**
> - 8,519 是 GE `PRIMITIVE(0x04)` 被解析器接受后的 DrawCall 数；全运行约 2 个 GE list/帧（`sceGeListEnQueue` 3,978/1,989）。每帧 1 clear + 8,518 content；19,509–19,530 三角形（2.16R 采样），旧 1.91M 19,544、1.93 19,534–19,551；**19,533 来自 1.73/1.84 旧日志，不是当前 1.91M/1.93 自动窗口值**。
> - 565.17 = 499.17 indexed + 66.0 fallback；旧 1.91M/1.93 = 147。旧 147 批次复算：64 种 state 组合、91 个状态段、56 个同状态相邻批、14 个 768 顶点满批、59 种纹理、depth function 7/1 为 133/14、depth write 开/关 119/28、additive 5、颜色 5、纹理尺寸 77/52/9/7/1；旧 State **不含 transform**，是按最终屏幕顶点跨 transform 合批。新 2.16R：106 页、53 个 eligible 段、499.3 indexed 批；页/段边界约 106、纹理 miss ≤108、index 容量 ≤28、vertex 容量 0，**页内额外批次中至少约 257 个来自 transform/depth/blend 等 Key**。565 的逐 Key 精确分布现有日志不可得，唯一 Key 数未知；需要逐 flush 记录 Key 指纹或只读重放。
> - GXM API 量级：旧 1.83/1.84 的 147 次 GXM submit 约 **2.5046 ms**；新 2.16R 的 499.17 indexed issue **5.587 ms**，66 个 fallback 按 ~10µs/批估算约 0.7ms；总 GXM API 约 6.3ms。**147→565 的 GXM API 差额最多约 3–4ms，不是 227ms。** 227.101ms 的 `draw` = wait 167.254 + indexed issue 5.587 + 其余约 54.26；worker 339.4ms 另计。
> - 第二 worker 的作用：2.15R 同一 565 提交的 detailed draw 380.872ms → 2.16R 227.101ms；worker 196.7/143.0ms（2.16R 六采样），owner wait 167.5ms，`sync=0`（两个 worker 都在运行，未退化为同步翻译）；两路只并行 draw sink 之后的 DrawCall 几何，不并行 GE 命令解析/状态机。线程无核亲和，优先级 0、栈 64K。`Key.blend` 存在但 `issue()` 未见显式 blend 状态设置，需额外核对。

> 本报告回答用户 7 个问题，重点回答“260 ms GE 中多少是真正不可避免的图形工作、多少是转换方式带来的额外开销”。所有数字来自 2.16R 真机日志 `work/cuga-psv/psv/ar7/auto216-20261221-1652`、2.14R/2.15R 日志、1.91M 日志与旧 1.93 对照；源码位置以 `work/cuga-psv/psv/run216` 为准。第一版未完成的 GE 命令类型精确计数和 565 批次状态明细已标注缺口。

## 1. 结论先行（最重要）

**260.793 ms 的 2.16R 主线程 GE 时间，不是 260 ms 的 GPU 或不可避免图形工作。** 分解如下：

| 项目 | 时间 | 性质 |
|---|---:|---|
| 主线程 GE（`[perf] ge`） | **260.793 ms** | CPU；含等待，不等于有效工作 |
| 其中：等待两路几何 worker（`[lanes] wait_us`） | **167.254 ms** | 主线程空等；不是计算 |
| 其中：indexed GXM issue（`issue_us`，499.2 of 565.2 submits） | **5.587 ms** | 66 legacy submit 不在 Issue 内；其 GXM 时间在 draw 其余 |
| 其中：主线程其余（GE 解析/状态/捕获/拷贝等） | **87.952 ms** | 主线程 CPU（260.793−167.254−5.587） |
| 两路几何 worker CPU（`work_us` 196.334+143.073） | **339.407 ms** | 独立线程 CPU；不在这 260.793 内 |
| present（display/GPU wait/swap） | **15.215 ms** | GE 之外；不是纯 GPU 工时（60Hz 节拍） |
| `[perf] draw` | 227.101 ms | **包含 167.254 ms wait + 5.587 ms issue**；不是 GXM 提交 |
| GE 之外 | 65.033 ms | display/audio/其他主线程开销 |
| 2.16R 主线程有效 + worker CPU | **约 432.946 ms** | 93.539（issue+其余）+ 339.407 |
| 旧 1.93 同游戏参照（§267） | 全帧 **271.357 ms**，GE **140.638 ms** | 已知最快实现，不是理论下界 |
| 旧 1.93 的 present / 解释器 | 11.864 ms / 76.246 ms | 旧架构 |

由此得到的判断：

- **GPU 真实工时未知。** present 15.215ms 是 display/GPU wait/swap；GXM BENCH 在 12–2048 三角形都约 16.68ms/帧（60Hz 节拍）。不能把 15.215ms 当成“GPU 必须的 15ms”，也不能由现有日志给出 260.793ms 中“GPU 不可避免”的精确值。
- 2.16R 的 CPU 图形工作约 **432.946 ms**（主线程有效 93.539 + 两路 worker 339.407），而旧 1.93 的 GE **140.638 ms**、全帧 **271.357 ms**（GE 140.638 + 解释器 76.246 + 其他 54.473）。旧 AOT 去掉 76.246ms 解释器，但新 Cuga 几何/转换 CPU 更多，总 CPU 比旧全帧多 **161.589ms**。
- **相对旧 1.93/1.91M GE 的墙钟额外开销：120.155/112.081ms，占 260.793ms 的 46.1%/43.0%。** 旧 1.93/1.91M 的 GE 本身仍是 CPU GE（含 CPU projection 48.495ms、texture 17.487ms、状态/提交），不是理论下界；GPU-first 或其他架构可能做到 141–149ms 以下。**292.308ms 是 CPU-time 额外（432.946−140.638），不是 GE 墙钟差值。**
- 因此，**260.793ms 是 CPU 时间，其中至少 112–120ms 可归因于相对已知最快实现的转换/提交额外开销；141–149ms 有“同等工作量”的已知实现参照，但也不能称为不可避免。** 其中 167.3ms 是主线程在等两路 worker；worker 又另占 339.4ms CPU；GXM issue 只有 5.587ms。
- 30 fps：即使 GE 降到 1.93 的 140.638ms、保留 2.16R 的 GE 外 65.033ms，仅约 **205.671ms/4.862fps**；整机回到 1.93 是 271.357ms/3.685fps；仅 GE=0 保留 GE 外 65.033ms 也只有 15.38fps。**修掉 2.x 开销本身不足以 30fps；60fps 当前架构不可达。**

**关键修正：** GXM 提交不是 227 ms；227 ms 是包含 worker 等待的 draw 计时。实际 GXM issue 仅 5.587 ms，565 次提交不是当前的主要瓶颈。真正的主要成本是两路 worker 339.4 ms + 主线程 93.5 ms 的 Cuga 几何/状态/批处理，以及主线程空等 167.3 ms。

## 2. 从 PSP GE 命令入口到每帧图形链

2.16R 的 GE 入口在 `work/cuga-psv/psv/run216/psv_media.cpp`：

1. 游戏调用 `sceGe_user::sceGeListEnQueue` / `sceGeListEnQueueHead`：`psv_media.cpp:711-712`（HLE 注册）；处理函数 `enqueue` 在 `:698-710`，创建 `GeList{pc,stall,callback}`（`:64-69`），存入 `ge_lists`（`:90`），然后**同步**调用 `run_ge_list`（`:708`），最后 `kernel().finish`。`sceGeListUpdateStallAddr` 在 `:713-723` 也会重新 `run_ge_list`；`sceGeListSync`/`sceGeDrawSync` 在 `:724-733` 只检查/清理已完成列表。
2. `run_ge_list`（`:370-421`）：设置 GE signal/raw-vertex/draw/transfer sinks；`media().ge.set_draw_sink` 的 lambda（`:394-399`）对**每个 GE draw 命令**调用 `draw_game(call)`（`:398`），并每 128 次检查 `session_guard`（`:395`）。`media().ge.execute`（`:408`）是 Cuga 的 GE 命令解释器（`gpu::GeState`，见 `work/cuga-psv/profiles/mhp2g/host/gpu/ge_state.cpp`）。`media().renderer->finish_gpu()` 在 `:406`，**位于 GE 计时器之前**；GE 计时器 `frameprofile::Timer measure(frameprofile::c.ge)` 在 `:407`，只包住 `execute`（含 draw sink 内的渲染/等待/issue），不包含 `finish_gpu`。
3. `draw_game(call)` 调用渲染器。2.16R 使用 `measured_renderer`（`run216/measured_renderer.hpp`）；它使用 `OrderedLanes`（`:342-359`）而不是 2.15R 的单线程 `Pipeline`。GE draw 被送入 `IndexBatch`；几何页交给两路 worker；主线程按键/批次 flush 后通过 `Issue`/`gxm.hpp` 的 `vita2d` 程序提交 GXM。
4. 每帧：`psv_media.cpp` 的 `[perf]`（`:205-214` 附近，`frame_profile.hpp:55-57`）记录 `calls/tstart/ge/draw/tex/proj/present/audio`；`[lanes]` 由 `meter.hpp:11-18` 记录 `submits/pages/work_us/wait_us/issue_us/indexed/bytes`。`present` 在 GE 之外；`run_ge_list` 的 `finish_gpu` 在 GE 计时之前。
5. 8,519 “calls”是 `gpu::GeState::execute` 逐条 GE draw 命令触发的 draw sink 调用（`run_ge_list` 的 `draw_game`），**不是** `sceGeListEnQueue` 的调用次数。全 1,989 帧 `sceGeListEnQueue` 仅 3,978 次（约 2 次/帧）；一个 GE 列表内包含大量 draw 命令。8,519 = 1 个 clear + 8,518 个 content；19,526 三角形由这些 draw 命令产生（平均约 2.29 个三角形/调用）；`[lanes] calls=8519` 与 `[perf] calls=8519` 是同一批 draw sink 调用。`calls`、`tris` 和 `submits` 的关系是：565.2 个 GXM 提交 = 499.2 个 `IndexBatch` flush + 66.0 个 legacy 提交（索引路径平均约 17.1 个调用/提交，总计约 15.1 个调用/提交）；旧 1.93/1.91M 记录为 8,519 调用/19,544 三角形/147 次 GXM 提交（约 58 个调用/提交）。
6. 每帧完整链（2.16R）：游戏 GE 列表 → `sceGeListEnQueue` HLE → `run_ge_list` → `gpu::GeState::execute` 解析 GE 命令 → draw sink（8,519 = 1 clear + 8,518 content）→ `draw_game` → `measured_renderer`/`OrderedLanes` → 两路几何 worker（翻译/裁剪/顶点/索引）→ 主线程 `IndexBatch`（499.2 次 indexed flush）+ legacy 提交（66.0）→ `Issue`/GXM（indexed 5.587 ms）→ `vita2d`/GPU → `finish_gpu`/present（15.215 ms）→ swap。`ge` 260.8 ms 是主线程 `execute` 的范围，包含主线程等待 worker 的 167.3 ms，不包含 worker 339.4 ms，也不包含 `finish_gpu`/present 之外的主要 GPU 时间。

## 3. GE 命令类型（第四版；精确 opcode 计数仍缺）

- 旧 1.91M/1.93/2.14R 与 2.16R 每帧约 8,519 个 GE draw 命令（2.16R = 1 clear + 8,518 content）；旧 1.91M/2.14R 19,544 个三角形、1.93 19,534–19,551、2.16R 19,509–19,530（六样本均值 19,522.7；19,526 出现在 1856/1952 帧）；**19,533 来自 1.73/1.84 旧日志，不是当前 1.91M/1.93 自动窗口值**。2.16R 565.2 GXM submits = 499.2 indexed flush + 66.0 legacy submit；旧 1.93/1.91M 147 次提交。2.15R 起 565 submissions 已出现（raw/GPU WVP 路径），2.16R 双 worker 只是把同一 565 提交的 detailed draw 从 380.872 ms 降到 227.101 ms。
- 2.16R 的 `[perf]`/`[lanes]` 现有日志只给总计 `calls/tris/submits`，**没有按 GE 命令类型（primitive、texture、matrix/transform、state、transfer/list 等）的直方图**。`gpu::GeState::execute` 是实际命令解析器；命令枚举和每条命令的处理在 `work/cuga-psv/profiles/mhp2g/host/gpu/ge_state.cpp`。
- 目前能确认的统计：draw sink 调用 8,519/帧（1 clear + 8,518 content）、三角形 19,526/帧（六样本均值 19,522.7）、GXM 提交 565.2/帧（499.2 indexed + 66.0 legacy）、GE 列表入队全回放 3,978 次（约 2 次/帧，不是 8,519）、旧 1.93/1.91M 提交 147/帧。**按命令类型的完整计数需要只读重放 PC/Cuga 命令流或对 GE 解析器加计数（本轮禁止改代码，故留作缺口）；不能用现有 [perf]/[lanes] 总数冒充分类型统计。**
- 现有 PC 诊断（1.83/1.93 固定 RTC 帧 1800，非 2.16R 直接计数）：8,453 条带、55 个非带（51 indexed + 4 非 indexed）、11 个 through；条带中 6,346 indexed / 2,107 非 indexed；纹理 key 重算约 108 次/帧（8,519−reused 8,411）；没有 matrix/state/texture opcode 计数。2.16R 日志没有 PRIM subtype 计数；若要把这组 subtype 分布归给 2.16R，需要“同输入流、不同渲染器”的假设。
- 3 条 DeepSeek 子线程均已完成；第三条（GE 命令类型/PC 命令流）补充了旧 147 批次状态分布、565 约束和 opcode 缺口。Codex 独立复核待额度恢复。**精确的 GE opcode 类型直方图、565 的逐 Key 唯一状态数、worker 内部裁剪/蒙皮/复制分项仍不能从现有 `[perf]`/`[lanes]` 得到；必须新增只读计数器或保留 DrawCall 流重放，本轮禁止改代码所以未做。**

## 4. 565 次提交的构成（源码结构；精确分布待定）

- `gxm.hpp` 的 `IndexBatch`（`run216/gxm.hpp:30-137`）按 `Key` 分组：`texture`、`transform`（4×4 矩阵）、`function`（depth function）、`test`/`write`、`blend`（`:22-28`）；`append` 在 key 变化或 index/buffer 容量达到上限（8192 索引/65535 顶点，`:110/:120`）时 `flush`。
- **565.2 = 499.2 个 `IndexBatch` flush + 66.0 个 legacy/non-indexed submit**（总 `submissions` 565.2 − indexed `m.sub` 499.2）。565.2 是 GXM draw 提交总数，不是 565 个唯一图形状态。`Issue` 的 5.587ms 只包住 499.2 个 indexed 提交；66 个 legacy 提交的 GXM 调用时间在 `draw` 其余内，未单独计时。`issue_us` 不能代表全部 565.2 的 GXM API 时间。
- 2.16R 的分组比旧 1.93/1.91M 的 147 次提交更碎（565 vs 147）；但 499 个 indexed 提交的 GXM API 只花 5.587 ms，**不是 227 ms 的来源**。227 ms 的 `draw` 中 167.3 ms 是 worker 等待。旧 1.91M 的 147 次提交/109.3 ms `draw` 是旧 CPU GE 路径的计时，不能与 2.16R 的 227 ms 直接当作同类“GXM 提交”比较。
- **565 的 499.2 indexed 批次的精确 Key 分布**（texture/transform/depth/blend/容量触发各多少）现有日志没有；已知约束：106 页（53+53）每页末最多一次 flush（最多解释约 106 个）、纹理 key 重算约 108 次（8,519−reused 8,411）、legacy 提交约 66 个；剩余批次来自 transform/depth/blend/页内 Key 变化/容量等。**唯一 Key 数未知，565 不是唯一状态数。** 要精确统计需逐次 flush 记录 Key 指纹或重放现有 PC 命令流。旧 1.93 因 CPU 投影把顶点变成屏幕空间，Key 不需要 4×4 transform，所以 147 次提交；新的 raw/GPU WVP 把 transform 放进 Key，是世界/视图/投影/视口变化必须拆批的结构性原因。

## 5. 两路几何的任务划分和同步

- 2.16R 的 `measured_renderer` 使用 `OrderedLanes`（`run216/measured_renderer.hpp:342-359`），`lane_renderer`/PC `perf/lanes.hpp` 中为两个 worker、按 128 命令快照页、最多 4 页在途的队列；worker 只读自己的输入副本，按原序回收；GXM 调用留在 owner/main 线程。2.16R `[lanes]`：两路各 53 页，work 196.334/143.073 ms，主线程 wait 167.254 ms，issue 5.587 ms，565.2 submits，499.2 indexed 批次，807,851 字节/帧。
- 主线程依次等待 worker 页完成、消费结果并提交 GXM；worker 只做几何翻译（GPU 不参与这次“翻译/批处理”的 CPU 部分；GPU WVP 已在 `vita2d` 顶点程序里对 in-bounds 几何做变换）。因此 2.16R 用 2 个 CPU 线程换来 `wait` 167 ms 的主线程空等和 339.4 ms 的 worker CPU，但总 CPU 432.9 ms，仍高于旧 1.93 的 271.4 ms（旧 1.93 单线程/旧 GE 路径）。
- 两路负载不均（196 vs 143 ms；各 53 页）导致主线程 wait 167 ms；4 核中主线程+2 worker+其他音频/游戏线程，并非 4 核都已用于渲染。`lane_renderer`/`OrderedLanes` 的完整同步（条件变量/信号量、页队列、owner 线程 GXM、flush 顺序）由子线程继续核对源码行号。
- 2.15R（无 lanes）light GE 417.550 ms、detailed draw 380.819 ms（全帧 draw 47.842 ms）；2.16R 的 `ge` 260.793 ms 看起来“下降”，但其中 167.254 ms 是等待 worker、339.407 ms 在 worker 线程；2.16R 的 wall 325.826 ms vs 2.15R 483.869 ms 是 2 路并行带来的 wall 改善，不是 CPU 工作量下降。2.16R 总 CPU 432.946 ms 还略高于 2.15R light GE 417.550 ms（计时口径不同；2.15R 的 worker/主线程拆分没有 `[lanes]` 数据）。
- 2.15R 的 detailed draw 380.819 ms 与 2.16R 的 issue 5.587 ms 不是同一量纲；2.15R 的 draw 含 IndexBatch/队列/等待，2.16R 的双路+矩阵缓存把 detailed draw 降到 227.101 ms，GXM API issue 5.587 ms。旧 1.93 的 detailed draw 109.304 ms 是旧 GE CPU 路径，不是 2.16R 的 GXM API。

## 6. 260 ms 中“不可避免”与“转换额外开销”的量化

### 6.1 已测/可推导

- 2.16R 主线程 GE 260.793 = wait 167.254 + GXM issue 5.587 + 主线程其余 87.952；主线程有效（issue+其余）=93.539。
- 其中 draw 227.101 = wait 167.254 + GXM issue 5.587 + 主线程 draw 其他约 54.260；GE 260.793 = draw 227.101 + GE 解析/其他约 33.692。
- 两路 worker 339.407；2.16R 总 CPU（主线程有效 + worker）约 432.946；总 wall 325.826（主线程 wait + 主线程有效 + GE 外 65.033）。
- present 15.215（display/GPU wait/swap，不是纯 GPU 工时）；audio 0.630；GXM issue 5.587；tex 1.777/proj 0.422 是 fallback 路径的 CPU 计时，IndexBatch 路径的纹理上传/投影未单独计时。
- 旧 1.93：全帧 271.357，GE 140.638，解释器 76.246，其他 54.473，present 11.864，audio 0.635。旧 1.93 GE 140.638 是同一游戏目前在 PSV 上**已知最快**的 GE 参照，不是理论下界。

### 6.2 结论

1. **“260 ms 里有多少是真正不可避免的图形工作？”** **GPU 真实工时未知。** present 15.215 ms 是 display/GPU wait/swap；GXM BENCH 在 12–2048 三角形都约 16.68 ms/帧（60Hz 节拍）；不能把 15.2 ms 当成纯 GPU 工时。2.16R 的 260.793 ms 是 CPU：`[lanes] wait` 167.254 + GXM issue 5.587 + 主线程其余 87.952；worker 339.407 ms 在另两个线程。**不能给出“GPU 不可避免 X ms”的精确值；141–149 ms 只是已知最快同游戏实现的 GE 参照，不是下界。**
2. **“有多少是低效转换方式带来的额外开销？”** 相对旧 1.93/1.91M GE 的**墙钟额外开销**为 **120.155/112.081 ms（占 260.793 ms 的 46.1%/43.0%）**。CPU-time 额外为 432.946−140.638=**292.308 ms**；2.16R 总 CPU（432.946）比旧 1.93 全帧（271.357）多 **161.589 ms**，其中 172.154 ms 被双路并行隐藏，剩余 120.155 ms 暴露在 GE 墙钟。已知最快参照 140.638/148.712 ms 本身仍是 CPU GE（含 CPU projection 48.495、texture 17.487、状态/提交），不是“不可避免”下界；GPU-first 等架构可能做到 141–149 ms 以下。
3. **“去掉 2.x 开销”不等于 30 fps。** 2.16R 325.826 ms 到 30/60 fps 需 9.78x/19.55x；1.93 271.357 ms 需 8.14x/16.28x；1.91M 272.792 ms 需 8.18x。即使 GE 降到 1.93 的 140.638 ms、保留 2.16R 的 GE 外 65.033 ms，也只有 **205.671 ms/4.862 fps**；整机回到 1.93 是 271.357 ms/3.685 fps；仅 GE=0 保留 GE 外 65.033 ms 也只有 **15.38 fps**；若 present 可重叠，剩余 49.138 ms 约 **20.35 fps**。30 fps 必须同时压缩 GE 和 GE 外其他 CPU 开销；60 fps 当前架构不可达（present 15.215 + audio 0.630 已近 16.7 ms 预算）。
4. **旧 1.93 的 140.6/271.4 ms 仍远高于 30 fps 的 33.3 ms。** 2.x 新架构比旧 1.93 更慢，说明“Cuga→PSV”现阶段在性能上是负收益；下一阶段若继续，需要重新设计 CPU 几何/批处理/提交流程（旧 1.93 的 GE 路径反而更快），而不是在当前 2.x Cuga 路径上打补丁。

### 6.3 尚未单独测量的部分

- GPU 实际 WVP/光栅/纹理时间（需要 GPU 计时/关闭 present 的对照；现有日志只有 present）。
- 每条 GE 命令/每类状态的耗时（需要只读重放或对 `gpu::GeState` 加计数器；本轮不改代码）。
- 565 批次按 Key/容量拆分的准确分布（当前只有总数 565.2）。
- 两路 worker 的精确同步/队列开销分解（`work`/`wait`/`issue` 已测；`work` 内部按页翻译、裁剪、复制、IndexBatch 的分项待子线程从源码/PC 数据推导）。

## 7. 对下一阶段的含义

- 不能把 2.16R 的 260 ms 当作“PSV GPU 只能跑 3 fps”的证据；GPU 侧只占约 15 ms，主线程/worker 的 Cuga CPU 几何占绝大多数。当前 2.x 的 CPU 工作量比旧 1.93 更大，且没有转化为 30 fps。
- 565 次 GXM 提交不是主要问题；把编译器/批处理进一步合并 GXM 提交只能省很小一部分（issue 5.587 ms）。
- 真正的下一阶段问题是：**能否把 8,519 个 GE draw 命令/19,526 三角形的 CPU 处理，从当前的 Cuga 几何翻译（worker 339.4 + 主线程 93.5）降到旧 1.93 的 140.6 ms GE 以下，甚至接近 33 ms？** 这需要比较旧 1.93 的 GE 路径与 Cuga `gpu::GeState`/页面翻译/`IndexBatch` 的每一步，而不是继续用新 2.x 路径做小修。
- 若 30 fps 是硬目标：先量化旧 1.93 的 GE 140.6 ms 中哪些是真正的命令处理/基础几何、哪些可并行/可批处理；再决定是否值得做 A（旧 1.93 渲染器 + Cuga AOT/4 核）或 B（PSV-native 渲染器）。旧 1.93 本身 3.685 fps，说明目标极难；不能对 30 fps 做无依据承诺。
- 本轮不改代码、不部署、不任务测试；PSV 当前为 1.93（21:10 已 reboot），1.91/1.89 本地、2.15R/1.93 退存保留。等用户新想法/架构选择。

## 8. 证据与待完成

- 2.16R 数据：`work/cuga-psv/psv/ar7/auto216-20261221-1652`（errors.log 的 `[perf]`/`[lanes]`/`[scene]`/`[split]`/`[memory]`）。
- 2.14R/2.15R：`auto214-20261221-1741`、`auto215-20261221-1912`；1.91M：`work/mem191-20261221-121813`；1.93：`outputs/开发总报告.md` §267、`work/bench200/compare.log`。
- 源码：`run216/psv_media.cpp:370-421,698-733`；`run216/frame_profile.hpp`；`run216/meter.hpp`；`run216/gxm.hpp`；`run216/measured_renderer.hpp:342-359`；`profiles/mhp2g/host/gpu/ge_state.cpp`；`run216/psv_media.cpp` 的 `run_ge_list`/draw sink。
- 三条 DeepSeek 子分析线程：GE 链与 8,519/565/两路；耗时与额外开销；GE 命令类型与 PC 命令流。结果合并入下一版。
- Codex 独立复核：CLI 目前额度受限（恢复 2026-12-27 06:03），尚未启动；已准备交接任务 `work/GE-analysis-codex-handoff.md`，恢复后由 Codex 独立核查本报告的结论与缺口。
- 未完成缺口：GE 命令类型精确计数、565 批次按 Key/容量分布、GPU 实际渲染时间、worker 内部分项耗时。补齐这些需要只读 PC 重放/已有 PC 数据或新计时（但用户要求先不修改代码）。
