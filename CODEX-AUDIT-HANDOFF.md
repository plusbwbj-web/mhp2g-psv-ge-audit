# Codex 独立复核任务：MHP2G PSV GE 图形链、Worker 与 GXM

状态：Codex CLI 额度仍受限，恢复时间 2026-12-27 06:03；本任务尚未启动。**2026-12-22 follow-up：** 先读 `FOLLOWUP-20261222.md`、`GATHER-AB-REPORT.md`、`GPU-FIRST-B-PLAN.md`。最新结论：gather A/B/C 输出一致（digest `8866260707618551390`，四输出 bin SHA-256 `1224509D…`，raw mismatch 0），stage-off/stage-on 有 PC 数据，PSV 需 stage 实测；**SceShaccCg 真机测试失败**：`shacc.log` = `start`、`module rc=-2141581312`（`0x805A1000`，`sceSysmoduleLoadModule(SCE_SYSMODULE_SHACCCG)` 失败）后 `sceShaccCgGetVersionString` 卡死，`shaccgxm.log` 0 字节；**B/GPU-first 被 `libshacccg.suprx` 阻塞**；本地 SDK 有 `shacccg.h`/stub ≠ 设备运行时可用。A（1.93 GE + GE 外）约 4.862 fps；**当前没有已验证的 30 fps 路径**；60 fps 无。本次 SceShaccCg 测试为 2026-12-22 用户授权主代理执行的设备测试，设备已还原 1.91（`02df9a0f…`）；1.89/本地 1.93/存档/ISO/卡/音量未动；9 星任务未进入。Codex 恢复后请独立复核，不得修改代码、不得部署/操作设备；Grok 已复核部分不重复。

## 用户 7 个问题

1. 从 PSP GE 命令入口开始追踪。
2. 找出每帧完整图形处理链。
3. 统计不同类型的 GE 命令。
4. 统计顶点转换、裁剪、批处理、数据复制和 GXM 提交的具体耗时。
5. 找出每帧 8519 次调用的来源。
6. 确认 565 次提交分别对应哪些图形状态和绘制批次。
7. 分析两路几何处理的任务划分和同步关系。

用户尤其要回答：**当前 GE 耗时中，多少是真正不可避免的图形工作，多少是所选低效转换方式带来的额外开销？**

## 必须注意的口径校正（2026-12-21 23:2x，worker 子线程逐帧复核）

- `[lanes]` 六样本（196.334/143.073、wait 167.254、issue 5.587、indexed 499.2、bytes 807,851）对应 1701–1899 内 **1728/1760/1792/1824/1856/1888**（不含 1696），六帧均为 detail=1；六帧 `[perf]` 均值 **ge 266.997 / draw 227.288 / tex 1.781 / proj 0.416**。light/全窗口均值 260.793/227.101/1.777/0.422 与它们不是同一帧集。
- 因此旧稿 `260.793−167.254−5.587=87.952` 混用 light GE 与六样本 wait/issue；同帧为 `266.997−167.254−5.587=94.156`；六样本主线程有效约 **99.74 ms**（旧 93.539 错），owner+worker 约 **439.15 ms**（旧 432.946 错）；对旧全帧 271.357 的差约 +167.79 ms（旧 +161.589 错）。wait/issue/worker 三项归属不变。
- `565.2` 是全窗口、`499.2` 是六帧 indexed、`66.0` 是全窗口 legacy 偏移；`565.2=499.2+66` 只是量级关系；`807,851 B` 是六帧均值。

## DeepSeek 最新结论（请独立验证，不要照抄）

- **Worker 范围**：仅 `Page::translate → IndexBatch::append`；`Packet::capture`（raw bytes、384 B bones、indices）在 owner；worker 不调 GXM、不访问 guest 内存、不碰纹理。
- **Worker 操作量**：eligible 8,445 / legacy 74 draw → 66 legacy submit；raw 8,508 = 6,397 normal indexed + 2,111 sparse + 11 through。1.86 frame 1799 F：span 387,335（非 through 387,311）/ raw 5,588,434 B / weighted 181,056；2,111 sparse span 357,392 vs 13,063 count（92.3% span、32.9% count，约 96% 未引用）。1.79 sub185 gather 后 43,006 / 44.886 ms；2.16R ≈9×；1.90 mix 的 6,397/2,111 是 gather 后表象，2.16R 2,111 仍 indexed。中间 Vertex 15.5 MB；owner raw 5.59 MB + bones 3.27 MB + indices 79 KB；输出 807,851 B；67,989 → 58,299；1,677 boundary / 1,416 empty / 12,021 cut_refs / 2,604 cut_out；106 页、79.7 calls/页；PC 455 vs device 499.2；vertex 容量 flush 0、index ≤7。
- **Worker 分项**：339.407 ms 只是两路 `translate()` 合计，无子计时；`work_us` 是进程时间含抢占；`wait_us` 覆盖所有 consume（push、legacy flush、end；可能小部分在 present）；`tex`/`proj` 只覆盖 legacy（约 63 个非 through），eligible 8,445 的 `upload_game` 未计时；`proj` 不含 1,677 worker boundary 与 eligible；`Key.blend` 分组但 `issue()` 未设 additive（legacy submit 才设）。全跨度解码是最强候选、但无直接阶段毫秒；403>339 只是自洽性检查。下一步最低成本实验是 PC `RawStream gather` A/B（+ remap），不是先改 GPU-WVP batching。
- **GXM**：16 attrs/16 streams/16 textures/14 user UBO；14 是 UBO 数，不是 14 矩阵槽；U8/U16 非归一化，U8N/U16N 归一化；U16 index <64000；default/user UBO 最大字节、动态数组索引、user UBO 指针生命周期未在头文件说明。VTF 无 F32F32F32F32（F16×4 4 次采样、F32/F32F32 8/16 次），支持/性能未验证。`sceGxmDrawInstanced`/INSTANCE index source 存在，但无 `instanceCount`、本地无 `indexWrap`/INSTANCE semantics。`SceGxmProgram` 是已编译程序；patcher 不是源码编译器；无本地 psp2cgc、未链接 SceShaccCg、无 GXP；当前 `vita2d` program 2 attr/1 stream/1 WVP，无公开 setter，fragment 已链接。数据成本 +34.5 KB U8 / +69.1 KB U16 / +2.21 MB per-vertex F32 矩阵（0.81→3.0 MB+）；GXM API 最多省约 3–4 ms；表方案不解除 106 页/66 legacy，也不解决 387k span。**不推荐任何方案**。
- 旧 1.93 以 `bench193/media188.cpp`（BridgeLab GeState + `pair.hpp`，permissive `draw_full`，未启用 raw；`DrawCall.vertices` 已解码）为基线；旧 `State` 无 transform；CPU `game_projection`；旧 CPU Vertex 40 B → TV 20 B；147/64。2.14R 是同一 CPU 渲染器 + Cuga GeState（light 408.881）；2.15R GPU WVP+IndexBatch 已 565（light 417.550）；2.16R 双 worker/矩阵缓存（light 260.793；六样本 detail 266.997）。2.16R 565.2=499.2 indexed+66.0 legacy；旧 147。8,519 calls/19,522 tris；1.93/1.91M 19,544；19,533 来自 1.73/1.84 旧日志。
- 30/60 fps：2.16R 325.826 ms 需 9.78×；1.93 271.357 需 8.14×；GE=0 保留 65.033 仍 15.38 fps；60 fps 不可达。GPU 实际工时未测，`present 15.215` 不是纯 GPU。

## 必须核对的源码/日志

- 2.16R：`run216/psv_media.cpp`、`frame_profile.hpp`、`meter.hpp`、`measured_renderer.hpp`、`measured_queue.hpp`、`gxm.hpp`、`raw.hpp`、`projection.hpp`；Cuga `ge_state.cpp`、`triangle_indices.hpp`。
- 旧 1.93：`bench193/media188.cpp`、`bench193/pair.hpp`、`bench193/projection.hpp`；1.79 gather：`bench185/pair.hpp`、`bench185/frame_profile.hpp`、`bench185/analyze.py`。
- 新证据：`logs/pc-pr186.log`（1.86 F/G span）、`logs/pc-cuPages.log`、`logs/bench185-results.log`、`logs/bench185-vita79-auto.log`、`logs/bench200-stats.log`、`logs/count190-mix.log`；GXM 头 `source/vitasdk/.../gxm.h`、`shacccg.h`、`sysmodule.h`、`source/vita2d.h`、`source/cuga-psv/psv/run216/build.ps1`、`ge.vert`。
- 报告：`GE-ANALYSIS-SUPPLEMENT.md`、`GE-ANALYSIS-REPORT-v4.md`（含第五次校正）、`DEVELOPMENT-REPORT-EXCERPTS.md`（含 §319/23:2x）、`README-AUDIT.md`。

## 请 Codex 输出

- 独立复核上述计时器范围/包含关系与 23:2x 校正；找出错误或未证实处。
- 尽可能用只读 PC 数据/现有日志复核 8,445/74/66、387,335/43,006/2,111、1,677/12,021/2,604/1,416、67,989/58,299、106 页/455/499.2、15.5 MB/5.59 MB/3.27 MB/0.808 MB 等；指出任何口径混用。
- 独立复核 GXM 上限/工具链/方案数据与“无推荐”的边界；不要替用户选方案。
- 独立回答用户的关键问题，区分实测、推导、猜测，给出不一致项。
- 只读；不改代码、不编译/部署、不操作 PSV。等用户/主代理确认后再交回。
