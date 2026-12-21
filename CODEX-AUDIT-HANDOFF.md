# Codex 独立复核任务：MHP2G PSV GE 图形链与 260ms 拆分

状态：Codex CLI 额度仍受限，恢复时间 2026-12-27 06:03；本任务尚未启动。用户 2026-12-21 21:24 明确要求“让 DeepSeek Harness 和 Codex 共同完成”，并“先不修改代码”。DeepSeek Harness 的三条只读子分析线程均已返回，报告已到第四版 `outputs/GE图形链分析.md`。Codex 恢复后请独立复核，不得修改代码、不得部署/操作设备。

## 用户 7 个问题

1. 从 PSP GE 命令入口开始追踪。
2. 找出每帧完整图形处理链。
3. 统计不同类型的 GE 命令。
4. 统计顶点转换、裁剪、批处理、数据复制和 GXM 提交的具体耗时。
5. 找出每帧 8519 次调用的来源。
6. 确认 565 次提交分别对应哪些图形状态和绘制批次。
7. 分析两路几何处理的任务划分和同步关系。

用户尤其要回答：**当前 260ms 的 GE 耗时中，多少是真正不可避免的图形工作，多少是所选低效转换方式带来的额外开销？**

## DeepSeek 第四版的关键结论（请独立验证，不要照抄）

- 2.16R `[perf] ge` 260.793ms 是主线程 CPU = `[lanes] wait` 167.254ms + indexed GXM issue 5.587ms + 主线程其余 87.952ms；worker 339.407ms 在另两个线程；主线程+worker CPU 等效 432.946ms；全帧 325.826ms。
- `[perf] draw` 227.101ms 包含 167.254ms wait + 5.587ms indexed issue；不是 GXM 提交时间。`Issue` 5.587ms 只覆盖 499.2 个 indexed 提交；565.2 总提交中 66.0 个 legacy 的 GXM 时间在 draw 其余，未单独计时。
- GPU present 15.215ms 是 display/GPU wait/swap，不是纯 GPU 工时；GXM BENCH 在 12–2048 三角形约 16.68ms/60Hz；GPU 实际 vertex/raster/texture 未被现有日志单独计时。
- 2.15R 已经 IndexBatch+单路 worker+GPU WVP，且 565 submissions 已出现；2.16R 新增双路 OrderedLanes+页内矩阵缓存。2.15R detailed draw 380.872ms，2.16R 227.101ms；147→565 的结构原因是 raw/GPU WVP 把 4×4 transform 放进 IndexBatch Key，不是 2.16R 双 worker 引入。
- 旧 1.93 同游戏全帧 271.357ms、GE 140.638ms、解释器 76.246ms、present 11.864ms；旧 1.91M GE 148.712ms、解释器 74.275ms。旧 1.93 是当前已知最快 PSV 参照，不是理论下界。
- 2.16R 8,519 = 1 clear + 8,518 content 的 GE PRIM→DrawCall（`gpu::GeState::execute` 的 draw sink；不是 `sceGeListEnQueue` 数）；全 1,989 帧 `sceGeListEnQueue` 仅 3,978 次（~2/帧）；19,526 三角形；565.2 GXM submits = 499.2 indexed flush + 66.0 legacy submit；565 不是唯一状态数；旧 1.93/1.91M 为 8,519 calls/19,544 triangles/147 submits。
- 565 个提交的 Key/状态精确分布、GE 命令类型的精确计数是缺口；现有 `[perf]`/`[lanes]` 只有总数。需要只读重放 PC 命令流或只读解析器统计（用户要求先不改代码）。
- 旧 147 批次复算（`candidate.bin`，1701–1899 稳定）：64 种 state 组合、91 个状态段、56 个同状态相邻批、14 个 768 顶点满批、59 种纹理、depth function 7/1 为 133/14、depth write 开/关 119/28、additive 5、颜色 5、纹理尺寸 77/52/9/7/1；旧 State 不含 transform，按最终屏幕顶点跨 transform 合批。新 2.16R：106 页、53 个 eligible 段、499.3 indexed 批；纹理 miss ≤108、index 容量 ≤28、vertex 容量 0，页内额外批次中至少约 257 个来自 transform/depth/blend 等 Key；逐 Key 精确分布不可得。
- 旧 1.91M 三角形 19,544；1.93 19,534–19,551；2.16R 19,509–19,530；**19,533 来自 1.73/1.84 旧日志，不是当前 1.91M/1.93 自动窗口值**。
- 旧 147 次 GXM submit 约 2.5046ms；新 2.16R 499 indexed issue 5.587ms + 66 fallback 估算约 0.7ms，总约 6.3ms；147→565 的 GXM API 差额最多约 3–4ms，不是 227ms。现有日志无 GE opcode 直方图；GE texture/matrix/state/transfer 精确计数不可得。
- 260.793ms 是 CPU，不是 GPU；GPU 真实工时未知。相对旧 1.93/1.91M GE 的墙钟额外为 120.155/112.081ms（占 260.793 的 46.1%/43.0%）；CPU-time 额外 292.308ms（432.946−140.638）；已知最快参照 140.638/148.712ms 不是理论下界。即使 GE 回到 140.638ms、保留 GE 外 65.033ms，也只约 205.671ms/4.862fps；30/60fps 当前不可达。

## 必须核对的源码/日志

- GE 入口/链：`work/cuga-psv/psv/run216/psv_media.cpp:370-421, 698-733`；`run_ge_list`、draw sink、`draw_game`、`frameprofile::Timer c.ge`、`finish_gpu` 在计时器之前。
- 计时器：`run216/frame_profile.hpp`；`run216/meter.hpp`；`run216/measured_renderer.hpp:342-359`；`run216/gxm.hpp`；`run216/vita_renderer.hpp`；`perf/lanes.hpp`；Cuga `profiles/mhp2g/host/gpu/ge_state.cpp`。
- 2.16R 日志：`work/cuga-psv/psv/ar7/auto216-20261221-1652`；2.14R/2.15R：`auto214-20261221-1741`、`auto215-20261221-1912`；1.91M：`work/mem191-20261221-121813`；旧 1.93：`outputs/开发总报告.md` §267、`work/bench200/compare.log`。
- DS 第四版：`outputs/GE图形链分析.md`；完整过程：`outputs/开发总报告.md` §312-§317。

## 请 Codex 输出

- 独立复核上述计时器范围/包含关系，找出 DS 结论中的错误或未证实处。
- 尽可能用只读 PC 数据/现有日志补上：GE 命令类型计数、565 次提交的 Key/状态/容量分布、8,519/19,526/565/147 的对应关系。
- 独立回答用户的关键问题，区分实测、推导、猜测，给出不一致项。
- 只读；不改代码、不编译/部署、不操作 PSV。等用户/主代理确认后再交回。
