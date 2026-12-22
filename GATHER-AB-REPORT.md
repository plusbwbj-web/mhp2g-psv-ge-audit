# MHP2G PSV：顶点 Gather 阶段 A/B/C 报告（PC Harness）

时间：2026-12-22（+08:00）  
平台：PC x86 回放（`work/pcgame-c`，C: 盘构建）；PSV 仍为 1.93，未部署、未进入任务、未注入输入、未改真实存档/ISO/卡/卷。  
范围：1,989 帧回放；A = `CUGA_GATHER` 未设置（当前完整跨度解码）；B = `CUGA_GATHER=1`（仅解码实际引用顶点）；`CUGA_STAGE` 只控制计时。A/B 使用同一二进制、同一游戏数据副本（`work/pcgame-c/run/game.iso`、`perf162` 的 `ms0`/`main.elf`/`font.ttf`/`62d40c01.pcm`）。  
说明：`work/pcgame` 是指向 D: 的 junction；D: 空间耗尽导致链接失败，因此本轮可执行文件放在 C: 的 `work/pcgame-c`，未删除/替换旧 PC 产物。

## 1. 阶段 A：输出一致性

| 项目 | A（完整跨度） | B（仅引用顶点） |
|---|---|---|
| 最终 digest（1989 帧） | `8866260707618551390` | `8866260707618551390` |
| `baseline.bin` SHA256（470.96 MB） | `1224509D3BF59E6C852AC8BF691F0B3C6C0E00AEA2DBB4242B47B0FC1C853212` | 同左 |
| `candidate.bin` SHA256（470.96 MB） | 同上 | 同上 |
| `raw 1989`：calls/weighted/indices/mismatch | `8508 / 3797 / 67989 / 0` | `8508 / 3797 / 67989 / 0` |
| 运行中止（`ab`/`fatal`） | 无 | 无 |

- 四个输出文件（A 的 baseline/candidate、B 的 baseline/candidate）字节级 SHA256 完全相同。  
- A/B 的参考比较 `mismatch` 均为 0；B 的 compact 顶点映射在最终输出中与 A 一致。  
- 五项保证的验证落点：最终顶点属性/索引/蒙皮结果 → 输出 bin 字节一致 + digest 一致；DrawCall 顺序/Key → digest 与 `ab`/command 对比无中止；输出 digest → 两者相同。  
- 阶段计时只统计 worker `Page::translate`（`StagePage`）；主线程 harness 的 reference/candidate、`stream` 对比与 lane compare 不计入 stage 段。

## 2. 阶段 B：实际耗时（stage off）

### 2.1 lane 测量窗口（353 个测量帧）

| 指标 | A | B | 差值 |
|---|---|---|---|
| 1-lane 平均 | 6.8984 ms/帧 | 5.1816 ms/帧 | -1.7168 ms（-24.9%） |
| 2-lane 平均 | 5.2906 ms/帧 | 3.9342 ms/帧 | -1.3564 ms（-25.6%） |
| 2-lane 中位数 | 7.0367 ms/帧 | 5.1922 ms/帧 | — |

`pages` 行来自 harness 的 measure 窗口（1190–1260、1340–1410、1690–1900），含捕获/重放与队列开销，不是裸 worker 时间。

### 2.2 stress 捕获负载（stage off，实际 worker/lane）

负载：635,542 draws / 82,409,724 indices / 1,120.8 MB upload / 124,510 worker pages（A/B 完全相同）。

| 指标 | A | B | 差值 |
|---|---|---|---|
| worker 合计 | 10,365.8 ms | 8,644.8 ms | -1,721.0 ms（-16.6%） |
| lane `dt` 合计 | 10,844.8 ms | 9,469.4 ms | -1,375.4 ms（-12.7%） |
| wait 合计 | 7,878.9 ms | 6,238.0 ms | -1,640.9 ms（-20.8%） |

分 rep/lane：

| rep/lane | worker A→B (ms) | dt A→B (ms) |
|---|---|---|
| 1 / 1-lane | 1,748.4 → 1,484.8 | 2,312.2 → 2,093.3 |
| 1 / 2-lane | 1,823.8 → 1,532.7 | 1,762.3 → 1,586.8 |
| 2 / 1-lane | 3,318.2 → 2,739.5 | 3,943.7 → 3,396.6 |
| 2 / 2-lane | 3,475.4 → 2,887.9 | 2,826.6 → 2,392.7 |

## 3. 阶段 B：Page::translate 内部分段（stage on）

### 3.1 lane 生产 worker（1,989 帧；38,778 个 page；worker-only）

stage 计时器有开销，绝对值是“带计时器”；A/B 使用相同计时器。每帧 = 总计/1,989。

| 段 | A ms/帧 | B ms/帧 | 差值 | 备注 |
|---|---:|---:|---:|---|
| raw_init（slot/unique/source/remap 或全跨度分配） | 0.1727 | 0.4979 | +0.3252 | B 的 gather 初始化 |
| raw_decode（原始顶点读取+属性解码） | 1.8479 | 0.3342 | -1.5137 | -81.9% |
| raw_skin（并查/权重组装） | 1.4640 | 0.1709 | -1.2931 | -88.3% |
| raw_index（triangle indices） | 0.1408 | 0.1264 | -0.0144 | |
| raw_mismatch（worker 无参考比较） | 0 | 0 | 0 | harness 参考在主线程 |
| raw_validate | 0.0701 | 0.0651 | -0.0050 | |
| **raw_total** | **4.0597** | **1.5620** | **-2.4977** | **-61.5%** |
| raw_other | 0.3643 | 0.3675 | +0.0032 | |
| prepare | 0.1006 | 0.0857 | -0.0149 | 变换缓存 |
| safe | 0.1221 | 0.1126 | -0.0095 | AABB/support |
| boundary（CPU fallback） | 0.1022 | 0.0964 | -0.0058 | |
| pack（输出 Attribute/Index 组装） | 0.2621 | 0.2123 | -0.0498 | |
| flush（批次 flush） | 0.0048 | 0.0044 | -0.0004 | |
| append_other | 0.3682 | 0.3661 | -0.0021 | |
| **append_total** | **5.0197** | **2.4395** | **-2.5802** | **-51.4%** |
| **page（Page::translate）** | **5.1257** | **2.5342** | **-2.5915** | **-50.6%** |
| page - append_total（页尾部/flush） | 0.1060 | 0.0947 | -0.0113 | |

- page 数 A/B 均为 38,778（约 19.50 page/帧）；raw_total 每 page：A 208.2 µs，B 80.1 µs；page 每 page：A 262.9 µs，B 130.0 µs。  
- `raw_mismatch` 的 time 为 0：worker 的 `d.vertices` 参考为空；harness 主线程 `stream` 的参考比较仍在执行，A/B 的 `raw mismatch` 计数为 0。  
- `raw_init` 的 B 增量 = slot 全跨度初始化 + unique/source/remap；这是 gather 自身的代价。  
- **读取/解码拆分限制**：当前 `raw_decode` = decode 循环扣除 `raw_skin`/`raw_mismatch`；原始顶点字节 load 与 `component()` 转换交织在同一 `decode_one` 循环，没有再拆出单独的 `raw_read`。若必须把“Raw 顶点读取”和“属性解码”分开测，需要先在 `decode_one` 前显式把 raw bytes 拷到临时缓冲，再测转换，会引入并改变成本；本轮未做。当前 `raw_init` 是 gather/span 初始化，不是读取段。

### 3.2 stress stage on（所有 worker page：production + re-feed；153,854 pages）

| 段 | A 秒 | B 秒 | A µs/page | B µs/page |
|---|---:|---:|---:|---:|
| raw_init | 1.3118 | 3.8012 | 8.5 | 24.7 |
| raw_decode | 14.8817 | 2.5403 | 96.7 | 16.5 |
| raw_skin | 11.9094 | 1.3763 | 77.4 | 8.9 |
| raw_index | 1.0933 | 0.9837 | 7.1 | 6.4 |
| raw_validate | 0.5608 | 0.5264 | 3.6 | 3.4 |
| raw_total | 32.7962 | 12.3641 | 213.2 | 80.4 |
| raw_other | 3.0392 | 3.1363 | 19.8 | 20.4 |
| prepare | 0.7698 | 0.6837 | 5.0 | 4.4 |
| safe | 1.0135 | 0.9379 | 6.6 | 6.1 |
| boundary | 0.7859 | 0.7128 | 5.1 | 4.6 |
| pack | 1.8655 | 1.4850 | 12.1 | 9.7 |
| flush | 0.0359 | 0.0332 | 0.23 | 0.22 |
| append_total | 40.4043 | 19.3840 | 262.6 | 126.0 |
| page | 41.2391 | 20.1323 | 268.0 | 130.9 |
| append_other | 3.1375 | 3.1673 | 20.4 | 20.6 |

- stress stage-on 的 page 每页（A 268.0 / B 130.9 µs）比 stage-off stress cost 的实际 worker（A 83.25 / B 69.43 µs/page）高约 3.2×/1.9×，这是计时器开销 + production page 混入；绝对时间以 stage-off cost 为准，stage-on 只用于 A/B 相对分段。  
- lane 与 stress 的相对结论一致：decode+skin 大幅下降，raw_init 显著上升，raw_total 下降约 61–62%，page 下降约 50–51%。  
- 计时门：`stage_in_page` 只允许 worker `Page::translate` 内的段计时；lane 的 compare 用 `stage_pause` 排除；主线程 harness 的 reference/candidate/`stream` 不计入。

## 4. 阶段 C：优化优先级判断

### 4.1 输出一致性门

- 通过。A/B digest 一致、四个输出 bin 字节一致、参考 mismatch=0、无中止。  
- 结论：**不放弃 gather**；它输出一致，可作为架构候选。

### 4.2 5 ms / 80 ms 判据

- **PC 实际**：lane 2-lane 省 1.36 ms/帧（测量窗口）；stress 实际 worker 省 1,721 ms/负载（16.6%）；stage-on lane worker 省 2.59 ms/帧。按 PC 自身绝对毫秒，**低于 5 ms**——如果目标是 PC，不值得为它继续投入。  
- **PSV 投影**：已知 PSV 2.16R worker = 339.407 ms/帧（translate sum；2.16R light 260.793 + worker 339.407 = 432.946 CPU）。当前设备仍 1.93，本轮未部署；这是对 2.16R 目标的投影。按 PC 三种相对节省投影：
  - 25.6%（lane 2-lane）→ 87.0 ms/帧；
  - 16.6%（stress 实际 worker）→ 56.3 ms/帧；
  - 50.6%（lane stage-on worker）→ 171.6 ms/帧。
  - 即 PSV 潜在区间约 **56–172 ms/帧**，80 ms 门限落在区间内。PC 不能替代 PSV 的绝对毫秒；**必须用 PSV stage 实测确认**后再定最终优先级。  
- 目标仍是 PSV 30 fps（33.3 ms/帧）；即使取上限 172 ms，339.407→约 168 ms，仍远高于 33 ms；gather 是关键单项之一，但不是全部。下一步仍需 GXM/其他 CPU 项。

### 4.3 gather 之后的下一优先级（让数据决定）

B 的 raw 结构（lane stage-on，ms/帧）：raw_total 1.562；其中 **raw_init 0.498（31.9%）**、raw_decode 0.334（21.4%）、raw_skin 0.171（10.9%）、raw_index 0.126（8.1%）、raw_validate 0.065（4.2%）、raw_other 0.368（23.5%）。  
B 的 page 2.534 = raw 1.562 + 非 raw 0.972（38.4%）；非 raw 中 append_other 0.366、prepare+safe+boundary+pack 0.770、page 尾部 0.095。

1. **不要先继续削 decode/skin**：B 的 decode+skin 已只剩 0.505 ms/帧（B raw 的 32.3%）；A 曾是 3.312 ms/帧。  
2. **先优化 gather 初始化**：A 的 raw_init 0.173 → B 0.498 ms/帧（+0.325）。当前 slot 是 `raw_count`（≤65,535）全跨度填 65535，再 unique/remap/source；这是 B 最大 raw 段。方向：复用/代际标记、只清理实际使用项、避免全跨度 fill、减少 unique/source 分配；这是纯 gather 路径，不改变输出。  
3. **并行优化 append/page 输出路径**：B 的非 raw 0.972 ms/帧（38.4%）已大于 decode+skin（0.505）；优先 `append_other`（0.366）与 prepare/safe/boundary/pack（0.770）的真实成本，并单独优化 page 尾部的 final flush（0.095 ms/帧）。  
4. **把映射作为架构约束**：B 的 `source`/compact 映射必须覆盖所有消费者。PC 上实际需要映射的位置有：`IndexBatch` boundary 的 `game_projection`、lane `candidateDraw` 的 `b.draw(copy)`、`OriginalBatch` boundary；漏掉任一处都会出现 `b=0`/边界退化。PSV 移植必须逐项核对等价位置。  
5. **PSV stage 构建/运行是决策实验**：需要单独设备窗口（用户控制；不在 9 星任务中做）；本轮未改 PSV 源码、未部署，1.93 保持。

> **架构边界（勿误读 4.3）：** 以上 4.3 是 gather 内部的下一优先级。从 30 fps 目标看，2.16R 村庄 3.07 fps、GE=0 仍约 15.4 fps、30 fps 约需 9.8×；当前 CPU 几何+GXM 提交层不可达，GPU-first 渲染器仍是架构级主线（开发总报告 §312/§315/§319/§320）。gather 是 CPU 几何路径的补充/回退，不替代 GPU-first。
>
> **2026-12-22 续跑纠偏（开发总报告 §321）：** 本地 VitaSDK 已找到 `psp2/shacccg.h`、`libSceShaccCg_stub.a` 与 `SCE_SYSMODULE_SHACCCG = 0x003E`；PSV 运行时 SceShaccCg（`libshacccg.suprx`）可用，社区 Piglet/Pigs-In-A-Blanket/vitaGL 使用该运行时编译 GLSL/Cg。此前“无本地 psp2cgc/SceShaccCg/GXP”只指离线 psp2cgc/GXP；GPU-first 自定义 vertex shader（蒙皮/逐实例/instancing）不再被缺工具链阻塞。B（PSV-native/GLES 渲染器重写）可进入原型；下一步最小 SceShaccCg+GXM 自定义 shader 本地测试，再经用户设备窗口验证。不要用 gather 的 raw_init/append 微优化代替架构决策，也不要把“输出一致/raw -61.5%”当作 30 fps 达标。

## 5. 复现与证据

- 构建（C: 输出，避免 D: 链接空间不足）：
  - `node work/cuga-psv/psv/perf/lanebuild-c.cjs`
  - `node work/cuga-psv/psv/perf/stressbuild-c.cjs`
- 运行（同一 exe；A 不设 `CUGA_GATHER`，B 设 `=1`）：
  - `node work/cuga-psv/psv/perf/lanerun-c3.cjs pr182finalA` / `pr182finalB`
  - `node work/cuga-psv/psv/perf/stressrun-c.cjs pr182stressA` / `pr182stressB`
  - stage：加 `CUGA_STAGE=1`
- 证据日志：
  - `work/pcgame-c/run/pr182finalA/cuLanes.log`、`pr182finalB/cuLanes.log`
  - `work/pcgame-c/run/pr182finalstageA/cuLanes.log`、`pr182finalstageB/cuLanes.log`
  - `work/pcgame-c/run/pr182stressA/cuLoad.log`、`pr182stressB/cuLoad.log`
  - `work/pcgame-c/run/pr182stressstageA/cuLoad.log`、`pr182stressstageB/cuLoad.log`
- 输出 bin（470.96 MB × 4；本轮未纳入公开仓库）：`work/pcgame-c/run/pr182finalA/baseline.bin`、`candidate.bin`；`pr182finalB/` 同。
- 代码：`work/cuga-psv/psv/perf/raw.hpp`、`gxm.hpp`、`queue.hpp`、`lanes.hpp`、`stress.hpp`、`ab.hpp`、`stagepatch.py`；生成媒体已同步修复（B 映射/去 reference 误比较）。  
- 本轮未进入 PSV、未触发任务/输入/存档操作；真实 ISO/存档/卡/卷未写。

## 6. 复核与后续

- Codex 未启动（额度恢复 2026-12-27 06:03）。已记下：**Grok 复核过的部分不再交 Codex 重复**；Codex 后续只审未复核部分（如 PSV 集成/设备阶段），不重复此次 PC A/B 与 Grok 已覆盖内容。  
- 待用户确认的下一步（三选一/可并行）：
  1. 把 gather 移入 PSV 架构源码（先不部署），并准备 PSV stage 构建；
  2. 先在 PC 优化 B 的 `raw_init`（slot/unique/source）与 append/page 输出路径，再测；
  3. 先把本轮 A/B 脚本/日志/结果按 `PUBLISHING.md` 同步到公开审计仓库（排除 internal full report/agent-context/candidate/PPM/saves/API keys）。
