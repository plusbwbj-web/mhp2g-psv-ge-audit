# MHP2G PSV GE 图形链补充调查：旧 1.93 CPU Projection / 新 2.16R GPU WVP、Worker 与 GXM 批处理

> **2026-12-22 追加（最新状态以 `FOLLOWUP-20261222.md` 为准）：** 本文的“无本地 SceShaccCg 链接 / 无 GXP”只指离线 psp2cgc/GXP；本地 VitaSDK 实际有 `shacccg.h`/`libSceShaccCg_stub.a`。但 **PSV 真机测试失败**：`shacc.log` = `start`、`module rc=-2141581312`（`0x805A1000`，`sceSysmoduleLoadModule(SCE_SYSMODULE_SHACCCG)` 失败），随后 `sceShaccCgGetVersionString` 卡死；`shaccgxm.log` 0 字节；**B/GPU-first 被 `libshacccg.suprx` 阻塞**（`ur0:data/` 或系统来源未解决）。另见 gather A/B/C（`GATHER-AB-REPORT.md`）与 B 方案（`GPU-FIRST-B-PLAN.md`）。本文其余结论仍有效，但“GXM 无自定义 shader 工具链”的判断需按此更新。

日期：2026-12-21  
范围：只读源码/日志/PC 诊断；**未修改代码、未部署 PSV、未进行新架构实现、未操作 PSV**。  
依据：`outputs/GE图形链分析.md` 第四版（用户所称“第二版”是其中的耗时修正阶段；本补充以当前第四版和源码为准）、`outputs/开发总报告.md` §267/§298/§301/§312–§315/§317、`work/GE-analysis-codex-handoff.md`，以及旧 1.93、2.14R、2.15R、2.16R 的源码/日志。

> 标注约定：**【已证实】**＝源码/日志直接支持；**【合理推测】**＝基于已知源码、计数和硬件 API 的推断，但未单独测量；**【待验证】**＝需要新计数器/实验/硬件文档才能确认。本文只做技术比较，**不推荐**任何方案。

> **口径校正（2026-12-21 23:2x，子线程 23f71a09 逐帧复核）：** `[lanes]` 六样本（工人 196.334/143.073、wait 167.254、issue 5.587、indexed 499.2、bytes 807,851）对应 1701–1899 窗口内全部 32 倍数帧 **1728/1760/1792/1824/1856/1888（不含 1696）**，六帧均为 detail 帧（`[perf] detail=1`）；六帧 `[perf]` 均值为 **ge 266.997 / draw 227.288 / tex 1.781 / proj 0.416**。本报告引用的 light/全窗口均值 **260.793 / 227.101 / 1.777 / 0.422** 与六样本不是同一帧集（light 帧不打印 draw/tex/proj）。因此 `260.793−167.254−5.587=87.952` 混用了 light GE 与六样本 wait/issue；同帧口径为 `266.997−167.254−5.587=94.156`，六样本主线程有效约 **99.74 ms**（不是 93.539 ms），同帧 owner+worker CPU 约 **439.15 ms**（不是 432.946 ms）；对旧全帧 271.357 的差约 +167.79 ms（不是 +161.59 ms）。wait/issue/worker 三项归属不变；下文涉及 260.793/227.101 的地方均为 light/全窗口值，涉及 `[lanes]` 六样本的分解均应按 detail 266.997 口径理解。另外，`565.2` 是全窗口均值、`499.2` 是上述六帧 indexed 均值、`66.0` 是全窗口 legacy 偏移量（`565.2−499.2`）；三者不是同一帧集，`565.2=499.2+66` 只是量级关系，不能当作同一窗口的精确加和。`807,851 B` 同样是六帧均值。

## 0. 结论摘要

1. **旧 1.93 的 CPU Projection 与新 2.16R 的 GPU WVP 计算的确实是同一套 game transform（world → view → projection → screen），但两者的合批语义完全不同。**
   - 旧 1.93 在 CPU 上逐顶点做 `world/view/projection`，把变换结果烘焙进屏幕空间顶点；旧 `State` 只有 texture/color/depth test/write/add/function，**不含 transform**，因此不同 world/view/projection 的 draw 可以合进同一个 768 顶点批次（实测 147 提交/64 种 state）。
   - 新 2.16R 保留对象空间顶点，由 GPU 用 `_vita2d_textureVertexProgram` + `_vita2d_textureWvpParam` 做 `ortho * Key.transform`；`Key` 必须包含 4×4 transform。一个 `sceGxmDraw` 只能带一个 WVP uniform，因此不同 transform 的 draw 必须拆批；2.16R 为 565.2 提交（499.2 indexed + 66 legacy）。
2. **GPU WVP 本身确实省掉了旧 1.93 的 CPU 投影（~48.5 ms），但 2.16R 的 GE 主要成本并不来自投影，而是新的 Cuga 几何/批次路径**：2.16R light 主线程 GE 260.793 ms（含 167.254 ms 六样本 worker 等待）+ 两路 worker 339.407 ms CPU；此前给出的 432.946 ms 是 light/full 与六样本的混合值，六样本 detail 同帧 owner+worker 约 **439.15 ms**（`[perf]` ge 266.997）。旧 1.93 同游戏 light GE 140.638 ms、全帧 271.357 ms。2.14R（同一旧 CPU 渲染器/投影 + Cuga GeState）light GE 408.881 ms，已说明 **Cuga GeState/几何路径**本身比旧 1.93 的 BridgeLab GeState/old 1.x 路径慢很多；2.16R 的 GPU WVP 把 CPU 投影从 ~49.7 ms 降到约 0.4 ms，但 worker/批次开销更大。**子线程 23f71a09 的中间线索进一步指出：worker 内最大疑似来源是完整跨度解码（2.16R 8,519 draw span 387,335；2,111 稀疏 draw span 357,392 vs 实际 13,063，约 96% 浪费；1.79 sparse gather 43,006/约 44.9 ms）；如成立，transform/565 批是次级效应。该线索尚无直接阶段计时，按“重大线索/待验证”处理（见 §2.0）。**
3. **旧 1.93 可以在不同 Transform 间合批，是因为“变换已烘焙进顶点”**；新架构必须把 Transform 放进 Key，是因为“顶点仍是对象空间、WVP 是每批 uniform”。这是两种架构的直接因果，不是 index/buffer 上限造成的。2.16R 的 106 页、53 eligible 段、499.2 indexed 批、纹理 miss ≤108、容量 ≤28/vertex 0、页内至少 ~257 个额外批次来自 transform/depth/blend 等 Key 这一组约束，支持“transform 是主要拆批轴之一”，但现有日志仍不能把 565 逐 Key 精确拆开。
4. **Worker 339.407 ms 目前只能定位到“Page::translate 包含 RawStream 解码/蒙皮、triangle_indices、safe/clip、去重、Attribute/index 构造、Key/flush 等”，不能从现有日志给出各阶段精确毫秒。** 2.16R 没有 worker 内部子计时；PC 数据是整段/整页聚合；1.79 的蒙皮分类只能作为工作量代理。需要新计数器（见 §2.4）才能回答精确分解。**但子线程中间线索（§2.0）强烈指向“完整跨度解码”是最大单项：387,335 span / 2,111 稀疏 draw 357,392 vs 13,063 actual / 约 96% 浪费；1.79 sparse gather 为 43,006/约 44.9 ms。此线索未直接计时，最终报告待核对。**
5. **保留 GPU WVP 并减少 Transform 拆批，在技术上至少有四类候选**：①世界矩阵 CPU 预烘焙 + view/projection 仍交给 GPU；②每顶点 transform index + 变换表（uniform buffer 或 vertex texture）；③批内多 transform/实例化参数；④按 transform 排序/重排或 GPU 蒙皮。它们各有 GXM 支持/限制、开发成本和正确性风险；**本文不做方案推荐**。其中 ① 不换 shader、风险较低但把 world 乘法移回 CPU；②③ 需要自定义 shader/参数路径，保留 GPU WVP 但开发和验证成本高；④ 中“只排序”不能减少不同 transform 必须在不同 WVP 下绘制这一事实。
6. **一个必须与 batching 方案一起审计的现状**：2.16R 的 `Key`/`Attribute`/`issue` 路径不携带 per-draw color；但旧 1.93 CPU projection 的 `screen_vertex` 也把 color 置默认白，旧 `State` 的 color 只在 through/legacy 路径保留；2.16R 的 legacy `State` 也仍保留 color。**color 并不是主变换路径上明确的新回归**。明确的源码差异是 blend：`Key` 有 `blend` 布尔但 `issue()` 没有显式设置 blend；旧 additive 条件 `dst=10` 与新 `eligible` `dst=3` 不同；两条路径都未见显式 cull。任何“合并更多 draw”的方案都必须先保证这些状态不丢失；实际画面影响为**【待验证】**。

## 1. 旧 1.93 CPU Projection 与新 2.16R GPU WVP

### 1.1 旧 1.93：CPU 逐顶点投影 + 屏幕空间合批

源码：旧 1.93 以 `work/bench193`（`pr193`/`b193`）为基线；`bench193/media188.cpp` 明确为 BridgeLab GeState + `pair.hpp`（permissive，实际走 `draw_full`；1.93 未启用 `set_raw_vertices`，`DrawCall.vertices` 已是解码后的浮点顶点）。旧 CPU 投影在 `bench193/projection.hpp`；旧 `Vertex` 为 40 B（position float4、normal float3、texcoord float2、color uint32），最终送入 vita2d 的 `vita2d_texture_vertex` 为 20 B（x,y,z,u,v，屏幕空间）。`work/bench200` 是 1.93 诊断/成对版本（State、pending 与 768 相同，行号不同）；`work/bench200/media200.cpp`/`pcge200.cpp` 是 BridgeLab GeState/旧 GE 入口。2.14R 的 CPU 参考路径使用同一套 `game_projection`，但 GE 输入端改为 Cuga GeState；2.16R 使用 `run216` 的 Cuga raw + IndexBatch。

- **投影/裁剪**：`game_projection::convert()`（`run216/projection.hpp:105-202`；与旧 1.93 CPU 路径同源）对每个 draw 的每个顶点做 `world → view → projection`（NEON/SSE/标量顺序固定，`:129-138`），齐次裁剪（`:171-199`），透视除法、视口映射、UV 处理在 `screen_vertex()`（`:73-85`）中完成；strip 有共享顶点缓存（`:125-141`）；对透视插值误差受限的三角形会细分（`:86-104`）。旧 `pair.hpp` 随后还以 `clip()`（`:684-718`/`:97-118`）在屏幕空间按 GE scissor 裁剪。
- **顶点结构**：旧渲染器的 `Vertex` 经投影后是屏幕空间位置；CPU 侧生成 `vita2d_texture_vertex`/`TV`（`pair.hpp:25`，x,y,z,u,v），并做 `2*x, 2*y, z*0.48/65535, u/width, v/height` 的 vita2d 屏幕映射（`:940`、`:1125`）。
- **状态**：旧 `pair.hpp` 的 `struct State`（`:962-968`）字段为 `texture, color, test, write, add, function`；**没有 transform / world / view / projection**。`pending` 按 `State` 相等合并，上限 768 顶点（`:1144-1155`）；`submit()` 用 `vita2d_draw_array_textured`（`:971-983`）。旧 CPU projection 的 `screen_vertex()` 将 color 置默认白，through/legacy 才保留 color（详见 §1.2.1）。
- **为什么可合并**：因为不同 draw 的 world/view/projection 已经在 CPU 顶点里被“烘焙”为屏幕坐标；只要 texture/color/depth/blend 状态相同，`State` 就相同，`pending` 不关心这些顶点来自哪个 transform。因此旧 1.93 实测 147 次提交/64 种 state（`candidate.bin` 复算；见第四版报告）。
- **实测成本**（旧 1.93 light/detail）：GE 140.638 ms（light）/178.933 ms（detail）；detail `draw` 109.304 ms 内 `projection` 48.495 ms、`texture` 17.487 ms；解释器 76.246 ms。注意：旧 1.93 的 `draw`/`projection`/`texture` 是 detailed 帧数值，light 帧不单独记录 `draw`；旧 light GE 140.638 ms 与 detail GE 178.933 ms 的差含探针。

### 1.2 新 2.16R：GPU WVP + IndexBatch Key

源码：`work/cuga-psv/psv/run216/`。

- **顶点保留对象空间**：`RawStream::translate()`（`raw.hpp:19-45`）只做 PSP 原始顶点格式解码、权重/骨骼蒙皮和 `triangle_indices` 展开（`triangle_indices.hpp:30-66`），**不在 CPU 做 world/view/projection**；输出 `Vertex` 仍为对象空间（`raw.hpp:33-42`）。
- **GPU WVP**：`gxm.hpp:22-28` 的 `IndexBatch::Key` 包含 `texture`、`Mat transform`、`depth function`、`test/write/blend`。`prepare()`（`:43-53`）计算 `clip = projection*view*world`、`mapped = screenScale*clip`；`Key.transform = mapped`（`:99`）。主线程 `issue()`（`:140-157`）通过 `_vita2d_textureWvpParam` 写入 `ortho * Key.transform`，用 `sceGxmDraw(..., SCE_GXM_PRIMITIVE_TRIANGLES, SCE_GXM_INDEX_FORMAT_U16, ...)` 提交。一个 `issue()` 只有一个 `Key.transform`。
- **属性/缓冲**：`Attribute {x,y,z,u,v}` 20 B（`:29`）；index 为 U16；索引/顶点上限 8192/65535（`:120`）；`remap` 对每 draw 的顶点去重；`index`/`buffer` 构造在 `append()`（`:123-134`）。
- **边界/裁剪**：`safe()`（`:54-77`）先在 clip 空间做保守 AABB/半空间支持测试；安全的 draw 留给 GPU 裁剪；不安全的 draw 走 `boundary` 分支，调用 `game_projection::convert()`（`:100-118`），用 CPU 投影像/裁剪后的屏幕空间顶点，`Key.transform` 设为 identity，沿旧式处理。**关键计时口径：`frameprofile::c.projection` 的 0.422 ms 只包住主线程 legacy `draw_full` 的 `game_projection`（`measured_renderer.hpp:381`），不包含 worker 的 `IndexBatch` boundary fallback；后者的 CPU 投影/裁剪时间在 worker 339.407 ms 内，未单独计时。不能把 0.422 ms 当作 2.16R 全部 CPU 投影成本。** boundary fallback 仍在 IndexBatch 内，计入 499.2 indexed；66 legacy 是 IndexBatch 之外的状态路径。
- **批次上限/页**：`IndexBatch` 在 Key 变化、index>8192、vertex>65535 时 `flush`（`gxm.hpp:92-121`）；128 个 `Packet` 一页（`measured_queue.hpp:36-51`）；两路 `OrderedLanes`；106 页/帧（53+53）。
- **2.16R 是混合路径，不是纯 IndexBatch**：`eligible`（`gxm.hpp:78-84`）只覆盖 TriangleStrip、非 through、带纹理、全屏 scissor；不满足的 draw 走 legacy `State`/pending 768 路径（`measured_renderer.hpp:313-319,518-529`），对应 66 legacy 提交。`boundary` 的 CPU `game_projection` fallback 仍在 IndexBatch 内，计入 499.2 indexed；它没有被主线程 0.422 ms `proj` 计时覆盖。`RawStream` 产出 40 B `Vertex`（只填 pos/UV；normal 0、color 默认），再转为 20 B `Attribute`。

### 1.2.1 旧 1.93 的颜色/状态细节

旧 1.93 的 `game_projection` `screen_vertex()` 只填充 position/texcoord，`Vertex v{}` 的 color 为默认白；through 顶点不经过投影，保留原 color，但 through 走 direct，不进入普通 pending 合批。旧 `State` 的 color 取 `ready.front().color`；因此旧 1.93 的非 through CPU projection 路径同样没有 per-draw color（默认白），旧 through/legacy 才有 color。**旧 1.93 的 `State` 无 transform，但 color 也不是所有路径都有效；2.16R indexed 无 color、legacy State 保留 color 的结构与这一点相近，不能简单称为新架构独有的 color 回归。** 旧 additive 条件为 `src=2,dst=10,fixed_destination=0xffffff`（`bench193/pair.hpp:1141`），新 `eligible` 为 `src=2,dst=3`（`gxm.hpp:82`），且新 `issue()` 未显式设置 blend；这是需要核对的真实状态差异。
- **旧/新接口**：新 `gxm.hpp` 仍用 vita2d 的 `_vita2d_textureVertexProgram`/`_vita2d_textureFragmentProgram` 和 `_vita2d_textureWvpParam`，但每批把 WVP 写成 `ortho*transform`；这使它在不换 shader 的前提下实现了 GPU WVP，同时把 transform 放进 Key。

### 1.3 顶点、Transform、裁剪、批次对照

| 维度 | 旧 1.93（CPU Projection） | 新 2.16R（GPU WVP） |
|---|---|---|
| 顶点空间 | 投影后屏幕空间（CPU 烘焙） | 对象空间（CPU 解码/蒙皮后保留） |
| 顶点结构 | CPU `Vertex` 40 B（pos4/normal3/uv2/color4）→ 送 GXM `TV` 20 B（x,y,z,u,v，屏幕空间） | `RawStream` `Vertex` 40 B（只填 pos/UV；normal 0、color 默认）→ `Attribute` 20 B（x,y,z,u,v）+ U16 index |
| Transform 传递 | 每顶点 CPU：world→view→projection→screen | 每批 GPU：`ortho * Key.transform`；`Key.transform=screenScale*proj*view*world` |
| 裁剪 | CPU 齐次裁剪（`projection`），再屏幕空间 scissor clip | `safe` clip-space AABB；边界 draw 才 CPU `game_projection`，其余 GPU clip |
| 状态/批次键 | `State{texture,color,test,write,add,function}`；无 transform | `Key{texture,transform,function,test,write,blend}`；含 transform |
| 批次上限 | 768 顶点 | 8192 index / 65535 vertex；页 128 Packet |
| 每帧提交 | 147（64 state） | 565.2（499.2 indexed+66 legacy） |
| 投影成本 | 48.495 ms（detail，CPU） | 0.423 ms fallback（GPU WVP 不在此 timer 内） |
| 8,519 calls/19,544 tris | 是 | 是；19,522 tris（同 8,519 calls） |
| 旧/新 GE 访问 | 旧 1.x GE HLE（old GE） | Cuga `GeState`（raw）→ worker |

### 1.4 为什么旧可合、新必须按 Transform 拆

**【已证实】的因果链：**

1. 旧 `game_projection` 对每个顶点的 world/view/projection 在 CPU 上完成，最终 `TV` 是屏幕空间；变换信息已经“消失”在顶点坐标中。
2. 旧 `State` 不含 transform；`pending` 的相等条件只看 texture/color/depth/add/function，所以不同 transform 但同状态的 draw 可以进同一 `pending`，直到 768 顶点。
3. 新 2.16R 的 `RawStream` 只解码/蒙皮，顶点仍是对象空间；`Key` 必须带上 `screenScale*proj*view*world`。
4. 新 `issue()` 一个 `sceGxmDraw` 只写入一个 WVP（`_vita2d_textureWvpParam`）；同一批的顶点若使用不同 WVP，GPU 无法在一个 draw 中区分。于是不同 transform 的 draw 必须产生不同 `Key` 并 `flush`。
5. 2.16R 的结构性约束与此一致：106 页、53 eligible 段、499.2 indexed、纹理 miss ≤108、index 容量 ≤28、vertex 容量 0；页内额外批次中至少约 257 个只能来自 transform/depth/blend 等 Key。**【已证实】** 2.16R 565、旧 147；**【合理推测】** transform 是其中最大轴；**【待验证】** 精确的 transform 占比。

**注意：** 旧 1.93 的“可合批”不等于旧 1.93 的 GE 就快。旧 1.93 的 BridgeLab GeState/old 1.x 路径与 2.14R/2.16R 的 Cuga GeState 是两套解析/执行路径；旧 1.93 的 light GE 140.638 ms 与 2.14R（同一旧 CPU 投影/渲染器、但 Cuga GeState）light GE 408.881 ms 的差异，主要落在 Cuga GeState 的几何/命令处理，而不是 projection（48.495 vs 49.660 ms 很接近）或 batch（两者都是 147）。这是本轮补充调查中最重要的分层结论：

- 旧 1.93 light GE 140.638 ms、detail GE 178.933 ms；detail GE−draw 69.629 ms；detail draw 109.304 ms、projection 48.495 ms。**light GE−draw 约 31.3 ms 是用 light GE 减去 detail draw 的推导（light 帧不记录 draw 计时），不是独立实测。**
- 2.14R light GE 408.881 ms、detail GE 447.197 ms；detail GE−draw 332.774 ms（Cuga GeState）、detail draw 114.426 ms、projection 49.660 ms；light 与 detail 不应混用。
- 2.16R：Cuga GE 不再把全量投影放主线程；raw worker 339.4 + 主线程 GE 260.8（含 wait 167.3、issue 5.6、其余 87.95）；GPU WVP 把 projection timer 降到 0.423（fallback only），但 **Cuga raw 几何总量变大了**。

**【合理推测】** 新 2.16R 比旧 1.93 慢，第一因是 Cuga GE/raw 路径的 CPU 几何/命令处理（2.14R→2.16R 的 worker 339 与 2.14R GE−draw 332.8 量级一致），第二因是 transform Key 导致的 147→565 拆批，第三才是 GPU WVP 的 GPU 成本（未测）。**【待验证】** worker 339 内 decode/skinning/index/clip/dedup/batch 的精确比例。

### 1.5 对 CPU、复制、批次、GXM 的影响

- **CPU 投影**：旧 48.495 ms（detail）→ 2.16R 主线程 legacy `game_projection` 0.422 ms；**worker 的 IndexBatch boundary fallback 未单独计时**，CPU 投影/裁剪总成本不是 0.422 ms。GPU WVP 确实省掉了旧 safe 路径的逐顶点主投影，但 boundary fallback 与 worker 的 raw 几何仍在 CPU；**已证实/待验证**。
- **CPU 几何总量**：2.14R（CPU 投影+旧式 draw）light GE 408.881 ms；2.16R（GPU WVP+raw worker+IndexBatch）light GE 260.793 + worker 339.407 = 此前 432.946 ms（**该值是 light/full 与六样本的混合；六样本 detail 同帧为 ge 266.997、主线程有效约 99.74、owner+worker 约 439.15 ms**）；GPU WVP没有降低总 CPU，只是把部分工作并行到 worker；2.16R 全帧 325.826 ms（197 帧）vs 2.14R 477.094 ms（199 帧；197 帧同口径 474.738）是双 worker/并行的 wall 结果。**已证实/推导（口径见顶部校正）**。
- **数据复制**：旧 CPU 投影后 `TV` memcpy 到 vita2d pool（`pair.hpp:949-953`/976）；新 2.16R owner `Packet::capture` 复制 raw bytes + bones（`measured_queue.hpp:20-29`）、worker 建 `Attribute/index`、`issue()` 再 memcpy 到 vita2d pool（`gxm.hpp:143-146`）；输出 bytes 807,851/帧是 indexed 提交字节，不等于输入 raw 字节。**已证实**；输入字节/阶段耗时为**待验证**。
- **批次**：旧 147/64；新 565.2（499.2 indexed+66 legacy）；同一 8,519 calls 与约 19.5k tris。**已证实**。
- **GXM 提交**：旧 detailed 147 次约 2.5046 ms（1.83/1.84 诊断）；新 indexed 499.2 的 `Issue` 5.587 ms + 66 legacy 估算 ~0.7 ms ≈6.3 ms。565→147 的 GXM API 差额最多约 3–4 ms，**不是 227 ms**。**已证实/推导**。
- **227 ms draw**：`draw` 227.101 包含 wait 167.254 + issue 5.587 + 主线程其余 ~54.26；它不是 GXM 提交时间。**已证实**（与第四版一致）。

### 1.6 是否存在“保留 GPU WVP、减少 Transform 拆批”的方向

**存在技术方向，但都不是现有代码已经实现的；本文只列候选，不推荐**（详细比较见 §3）：

- 世界矩阵 CPU 预烘焙 + view/projection 仍由 GPU 做：`Key.transform` 变为 `screenScale*projection*view`，同帧内 view/projection 通常不变，跨 world transform 可合批；代价是 CPU 重做 world 乘法/蒙皮后变换。它不改变 GPU WVP 在 view/projection 上的价值，但会减少/消除 transform Key 分裂。
- 每顶点 transform index + 变换表（uniform buffer 或 vertex texture）：`Key` 去掉 transform，顶点携带索引；需要自定义 vertex shader，保留 GPU WVP/表查找。
- 批内多 transform 参数/实例化：需要 GXM instancing/每实例参数；游戏 8,519 个 draw 几何各不相同，是否可直接实例化**【待验证】**。
- 排序/分组：仅把相同 transform 的 draw 排在一起不能消除不同 WVP 的批次，只能减少状态切换；若改变绘制顺序会引入深度/混合/透明顺序风险。
- GPU 蒙皮：把 RawStream 的 decode/skinning 移入 GPU；需顶点格式、骨骼/权重、GPU shader/表，可能减少 worker 339，但已超出“只改 batching”的范围。

## 2. 2.16R Worker 339.407 ms 的逐阶段分解

### 2.0 子线程 23f71a09 发现（操作量已由最终报告核对；仍无 worker 子计时）

子线程 23f71a09 在只读调查中报告以下线索，**尚未直接阶段计时，按“重大线索/待验证”处理**：

- 2.16R worker 入口确实是 `Page::translate → IndexBatch::append`；`Packet::capture`（raw bytes、384 B bones、indices 向量）在 owner 主线程，不在 `work_us` 内。worker 只处理 eligible 的 strip；PC 同代码 `pr182lanes1/cuLanes.log` 的 shadow 计数为 routed=8,445、legacy=74 个 draw（2.16R 565.2 submits = 499.2 indexed + 66 legacy；74 legacy draw 合并成 66 submits）。
- **2.16R raw 路径解码完整顶点跨度**：每个 indexed draw 的 `raw_count = highest - lowest + 1`，不复用 1.79 的稀疏 gather。1.86 PC 同输入流 frame 1799 的 F 行：8,519 draw 总 span 387,335 顶点（原始字节 5,588,434 B），其中 weighted span 181,056；2,111 个稀疏 draw 的 span 357,392，而实际 count 仅 13,063（G 行），约 **96% 解码浪费**。1.79 sub185 用 sparse gather 后 decode 仅 43,006 顶点（约 44.9 ms）；2.16R 因 `raw_vertices` 为真不再 gather，worker 解码 387k 顶点。**这很可能是 196+143 ms 的最大单一来源；尚未直接计时，需阶段计数器验证。**
- 因 1.79 gather 会清空 indices，1.90 mix 的“6,397 indexed / 2,111 非 indexed”是 gather 之后的表象；2.16R 这 2,111 个稀疏 draw 仍保留 index list，实际是 indexed、且 span 巨大。**不要把 1.90 的 indexed/non-indexed 分类直接当作 2.16R worker 输入。**
- 边界量（同样 PC 同代码）：1,677 个 eligible draw 走 `safe()=false` → worker CPU `game_projection::convert`/clip；cut_refs=12,021 elements，cut_out=2,604，1,416 个裁剪为空。safe 路径仅做 AABB；safe draw 不逐顶点做 world/view/proj；`prepare` 只合成矩阵，GPU WVP 做 object→clip。`proj` 0.422 ms 仅计时 owner legacy 的 `game_projection`，**不含 worker boundary，也不含 eligible 路径**。
- 当前 PC shadow 全局单 IndexBatch 约 455 批，设备按页 499.2 批；页内切批约多 44 批。`work_us` 是 `Page::translate` 的进程时间计时（含抢占，不是 per-thread CPU time）；两路 53/53 页但 196.3 vs 143.1 ms，负载/调度（核/优先级/抢占）原因未定。
- 807,851 B/帧只是 indexed 输出（20 B Attribute + 2 B U16 index；约 34,565 attrs + 58,278 indices）；输入 raw bytes 约 5.59 MB/帧 + 8,508×384 B bones（owner capture）来自不同口径，二者不可混为同一量。

**这改变了优先级判断：** transform Key 导致 147→565 是次级效应；**最大的疑似 worker 成本是完整跨度顶点解码（387k vs 43k 实际/1.79 sparse；2,111 个 draw 约 96% 浪费）**。恢复/实现稀疏 gather（旧 1.79 行为）是一个与 GPU-WVP batching **正交、可能大得多的**优化线索；它目前没有实现，也不在 §3 的 A–F GPU-WVP/batching 方案内。必须先做阶段计时验证，再做架构取舍。

### 2.0.1 最终核对补充（23f71a09；操作量已确认，阶段毫秒仍未知）

- **分类与路由（PC 同代码 frame 1989/1799）**：2.16R worker 处理 **8,445** 个 eligible draw；74 个 legacy draw 形成 66 个 legacy submit；raw 预处理 8,508 个非 through draw（6,397 正常 indexed + 2,111 sparse + 11 through）。1.90 mix 的“6,397 indexed / 2,111 non-indexed”是 gather 后表象，**2.16R 的 2,111 仍是 indexed 并解码全 span**。
- **跨度/蒙皮**：1.86 PC frame 1799 的 F 行：8,519 draw 总 span **387,335**（非 through 387,311）、raw 字节 **5,588,434 B**、weighted span **181,056**；2,111 sparse 的 span **357,392/仅 13,063 count**（占 92.3% span、32.9% count；约 96% 为未引用顶点）。1.79 sub185 用 sparse gather 后只解码 **43,006** 顶点（**44.886 ms**），2.16R 约 **9×**。权重应用按 span×n 约 **412,084 次/帧**（n=1/2/3…），前三大类型 `0x111a`/`0x9322`/`0x1322` 占 85.6% span。
- **数据量**：owner raw 约 **5.59 MB/帧** + 8,508×384 B bones ≈ **3.27 MB/帧** + indices 约 79 KB；worker 中间 `Vertex` 387k×40 B ≈ **15.5 MB/帧**；remap ≈0.775 MB、elements ≈0.136 MB；输出 Attribute 691 KB + U16 index 117 KB ≈ **807,856 B**（即 807,851）。输入/输出约 6.9×；`issue` 还会把 0.808 MB 再 memcpy 到 GPU pool（在 issue_us 内）。
- **裁剪/索引对账**：raw indices=**67,989** = 55,695 safe + 12,021 boundary cut_refs + 273 noneligible；输出索引 **58,299** = 55,695 + 2,604；indexed 三角形约 19,433。boundary **1,677**、其中 **1,416 空**；cut_out=2,604，丢弃 9,417 elements。边界 CPU 投影约 4,007 三角形，按 1.79 单位成本粗估约 11–24 ms（仅假设，不是 2.16R 实测）。
- **批次**：106 页、8,445/106≈**79.7 calls/页**（128 上限未满）；PC 单全局 IndexBatch 455 批 vs 设备 499.2，约 44 批来自页/legacy 插入；总 Attribute 34,565 < 65,535 ⇒ **vertex 容量 flush=0**；总 index 58,299 ⇒ **index 容量 flush≤7**。499.2 主要来自 Key（transform/texture/depth/blend）和页/legacy 切批，不是容量。
- **计时口径**：`work_us` 是进程时间、含抢占，不是 per-thread CPU；`wait_us` 覆盖所有 `consume()` 等待（push 回压、legacy flush_indexed、end 收尾），其中可能有一小部分在 present；`finish_gpu` 在 GE timer 之前；`tex`/`proj` 只覆盖 legacy（约 63 个非 through），eligible 8,445 的 `upload_game` 未计时；`Key.blend` 虽参与分组，`issue()` 未设置 additive blend（legacy submit 才设置）——正确性风险。
- **339.407 ms 的含义**：两路 worker `translate()` 时间和，按 8,445 draw≈40.2 µs/draw；lane0≈3.70、lane1≈2.70 ms/页；两路 53/53 页但差 1.37×，无 affinity、无 per-lane calls/span/bytes、无 per-thread CPU，原因未定。
- **自洽性检查**：若照搬 1.79 的约 1.04 µs/顶点，387k ≈ 403 ms，超过 339 ms；说明 2.16R 每顶点成本更低（不写 normal/color、owner 已 rebase index）或六样本 span 与 1.86 frame 1799 不同，不能把 387k 直接换算为 339 中的精确毫秒。
- **最直接的下一步（未做）**：在 PC 同代码上做 **RawStream gather A/B**（只解码 d.indices 引用顶点 + remap 按引用集合），用 digest 校验输出一致；这是量化“全跨度解码”在 339 中份额的最低成本实验，比先改 GPU-WVP batching 更直接。其次才是页大小/单双 worker/affinity、阶段计数器。

### 2.1 计时范围（已证实）

- 2.16R 的 `m.worker[lane]` 计时包住 `Pipeline::loop()` 里的 `p.translate()`（`measured_queue.hpp:85-88`）；`[lanes] work_us` 是每路 worker 的 `Page::translate` 时间，6 个采样帧，53+53 页，196.334/143.073 ms。
- `Page::translate()`（`:42-51`）只做：对页内 128 个 `Packet` 调 `IndexBatch::append()`，最后 `flush()`。`emit` 把 `Key/Attribute/index` 放入输出槽；owner 的 `consume()` 再按序 `emit_indexed`。
- `Packet::capture()` 在 **owner** 线程（`measured_queue.hpp:20-29`）：复制 DrawCall 字段、raw bytes、bones、texture 指针；**不是 worker 时间**。
- 纹理上传/`upload_game`、GXM issue、`set_game_depth`、present/swap 都在 owner；worker 不访问 guest memory，不调 GXM（`:13-14`）。**66 legacy 提交是 owner 的 legacy `State`/pending 768 路径，不属于 worker 339；IndexBatch 的 boundary CPU fallback 属于 worker 339 并计入 499.2 indexed。**
- 2.16R `[perf]` 的 `draw` 是 owner 的 draw 范围，包含 wait 167.254 与 issue 5.587；`ge` 是 owner 的 `execute` 范围（含 wait/issue），不含 worker 339。**口径校正：`[lanes]` 六样本是 detail 帧 1728/1760/1792/1824/1856/1888，六帧 `[perf]` 均值 ge 266.997；light/全窗口均值 260.793 与它们不是同一帧集。`260.793−167.254−5.587=87.952` 混用了 light GE 与六样本 wait/issue；同帧 `266.997−167.254−5.587=94.156`，六样本主线程有效约 99.74 ms，owner+worker 约 439.15 ms（不是 432.946）。wait/issue/worker 的三项归属不变。**

### 2.2 各阶段在源码中的位置

| 阶段 | 2.16R 源码位置 | 说明 |
|---|---|---|
| DrawCall 翻译/快照 | owner `Packet::capture`（`measured_queue.hpp:20-29`）；worker `IndexBatch::append`（`gxm.hpp:96-136`） | owner 复制字段/bytes/bones；worker 读 Packet，做 Key/裁剪/批次；**不是** GE opcode 解析（GE 解析在 owner 的 `GeState::execute`） |
| raw 顶点读取/格式转换 | `raw.hpp:19-45` | 按 PSP vertex_type 读 position/UV；`component()`（`:12-18`）处理 float/u16/s8 等；输出对象空间 40 B `Vertex`（只填 pos/UV；normal 0、color 默认）；old 1.93 CPU `Vertex` 也是 40 B（pos4/normal3/uv2/color4），最终 TV 20 B。**子线程线索：2.16R 每 indexed draw 解码 `raw_count=highest-lowest+1` 完整跨度，不复用 1.79 sparse gather；1.86 PC 8,519 draw span 387,335，2,111 稀疏 draw 357,392 vs 13,063 actual（96% 浪费）；1.79 gather 后 43,006（约 44.9 ms）。未直接计时，待最终核对。** |
| 蒙皮/权重 | `raw.hpp:33-42` | 有权重时按 bone 矩阵/权重累加；`weighted` 计数；1.79 旧分类中普通带权 2,571 + 稀疏带权 1,226 ≈ 3,797/8,519（约 44.6%）**【合理推测】** 可作为当前 worker 蒙皮工作量代理，不能当作 2.16R 实测占比 |
| 索引展开 | `triangle_indices`（`profiles/mhp2g/host/gpu/triangle_indices.hpp`） | strip/fan/triangles 展开；由 `raw.hpp:30` 调用；2.16R 8,519 calls，约 19,522 tris |
| 裁剪/安全 | `gxm.hpp:54-77` `safe`；`:100-118` boundary；`projection.hpp:105-202` | `safe` 做 clip-space 保守 AABB/半空间测试；boundary 才 CPU `game_projection`；**0.422 ms `proj` 只覆盖主线程 legacy `draw_full`，worker 的 boundary fallback 未单独计时**；其余由 GPU clip |
| 去重/Attribute/index | `gxm.hpp:123-134` | `remap.assign(d.raw_count,65535)`；每个顶点映射一次；`buffer.push_back(Attribute)`；`index.push_back(U16)`；byte 输出 807,851/帧 |
| Batch/Key/flush | `gxm.hpp:92-121` | Key 相等、8192/65535、页末 flush；499.2 indexed，66 legacy；`prepare()` 缓存 `world/view/proj/viewport`（`:43-53`） |
| 页输出/同步 | `measured_queue.hpp:36-51, 100-112` | 128 Packet/页；`Command{Key,v,i}`；2 pages/lane、最多 4 页在途；owner `consume` 按序取回；worker 信号量 |
| 其他/owner | `measured_renderer.hpp`/`psv_media.cpp` | 纹理上传、`set_game_depth`、GXM、wait/issue、present 都不在 worker；66 legacy 走 owner 的 legacy `State`/pending 768（`measured_renderer.hpp:313-319,518-529`）；boundary CPU fallback 在 worker 的 IndexBatch 内 |

### 2.3 能从现有数据推出的边界

- **只能确定** worker 总时间 339.407 ms（6 样本均值，196.334+143.073），以及它对应 106 页（53+53）、8,519 calls、19,522 tris、499.2 indexed+66 legacy、807,851 B 输出。
- 2.16R **没有** `RawStream`、`triangle_indices`、`safe`、`boundary/clip`、`remap/Attribute`、`Key/flush`、`Page signal` 的独立计时；PC `budget.log`/`cuLoad.log` 提供页/批次/索引/字节聚合以及整页 busy-sum/wait/owner-rest（1701–1899, 1 lane: 5.065/4.853/1.912 ms；2 lanes: 11.118/8.075/3.043 ms，PC 数据），不是 worker 各阶段毫秒；PC 页内 ABBA 对比不能直接当 PSV 的绝对分项。**PC 的 busy-sum ~5 ms vs PSV worker 339.407 ms 说明 PC/PSV 差距很大，但不能把 PC 分项比例直接外推到 PSV。**
- **【合理推测】** 在 worker 339 中，raw 顶点解码/蒙皮和三角形/索引生成将是主要部分（8,519 draws/19.5k tris；约 44.6% 的旧分类为带权蒙皮；每 draw 39.8µs），`safe` 每 draw 只做 AABB/半空间测试，Key/flush 和 Attribute/index 复制是中等部分。**worker 内部 boundary fallback 的 CPU 投影/裁剪也在 339 内，且未被 0.422 ms `proj` 计时覆盖；其比例未知。不能给出可信的百分比或毫秒；这仍是待验证假设。**
- `bytes` 807,851 是 **输出** Attribute+index（及 64B/批开销）量级，不是 Packet 的 raw 输入字节；Packet raw bytes 的输入量未在日志中统计。**已证实/缺口**。
- worker 页面负载不均（196.334 vs 143.073；53 页相同）说明页内工作量差异来自顶点数/蒙皮/裁剪/状态分裂/调度；不能仅以页数判断。**【已证实】** 53+53 页/数值差异；原因**待验证**。

### 2.4 精确分解需要的计数器/实验

1. 在 `Page::translate` 内按阶段计时（仅只读探针/临时测量版，不是本报告实现）：`RawStream::translate` 解码、蒙皮、`triangle_indices`、`safe`、boundary `game_projection`/clip、`remap`/Attribute/index 构造、Key compare、flush、Page signal；按页/按 draw/按 lane 记录。
2. 在 `IndexBatch` 记录每个 flush 的原因（Key 字段变化、8192/65535、页末、fallback/边界、legacy）；记录每批的 vertices/indices/bytes/transform hash。
3. 在 owner 记录 `Packet::capture`（bytes 输入量/时间）、`upload_game`（纹理上传/解码）、`set_game_depth`/`issue`、`wait`（已有）/`consume` 的分项。
4. 按 1.79 的蒙皮分类（static/weighted/sparse/Monet）与 2.16R 的 `raw` 分支交叉统计；当前 2.16R `RawStream` 只有 calls/weighted/indices/mismatch 计数器，日志未输出。**重点新增：每 draw 的 `raw_count`（span）、actual referenced count、weighted span、是否 sparse；2.16R 387k span vs 43k/13,063 actual 的浪费必须单独计时验证。**
5. 记录 `Packet::capture` 实际复制的 raw bytes/骨骼字节（owner），与 `Issue` 输出的 807,851 B 分开统计；当前两者（5.59 MB raw + 8,508×384 B bones vs 807,851 B output）口径不可互换。
5. PC harness 的页内 ABBA/分支对照需要保留输入 DrawCall 流并同窗口对比；不能只用整页聚合或探针开销推断。
6. GPU 端：`vita2d_wait_rendering_done` 是完成等待，不是 GPU 各 draw 的时间；需要 GPU 时间戳/性能计数器。

## 3. 保留 GPU WVP 与高效批处理的方案比较

### 3.1 本机 GXM 头文件能确认的 API/限制（事实）

来自 `work/vitasdk/arm-vita-eabi/include/psp2/gxm.h`：

- `SCE_GXM_MAX_VERTEX_ATTRIBUTES = 16`、`SCE_GXM_MAX_VERTEX_STREAMS = 16`、`SCE_GXM_MAX_TEXTURE_UNITS = 16`、`SCE_GXM_MAX_UNIFORM_BUFFERS = 14`（`gxm.h:1285-1288`）。
- `sceGxmReserveVertexDefaultUniformBuffer`（`:1591`）；`sceGxmSetVertexUniformBuffer(context, bufferIndex, bufferData)`/`sceGxmSetFragmentUniformBuffer`（`:1630-1631`）；`sceGxmDrawInstanced(context, primType, indexType, indexData, indexCount, indexWrap)`（`:1638`）；`sceGxmDraw`（`:1637`）；`sceGxmSetVertexTexture`（`:1617`）、`sceGxmSetFragmentTexture`（`:1628`）。
- `sceGxmProgram...`/`SceGxmProgram` 参数/默认 uniform 大小 API（`:1764-1786`）和 `sceGxmSetUniformDataF`（`:1893`）；`SceGxmVertexProgram`/`_vita2d_textureVertexProgram` 由 `vita2d` 提供（`gxm.hpp:8-11`）。
- 当前 2.16R 的 `issue()` 使用 **vita2d 的 default uniform buffer**（`sceGxmReserveVertexDefaultUniformBuffer`）写 16 个 float 的 WVP（`gxm.hpp:152-153`），不是自定义 shader/uniform buffer。
- `sceGxmSetVertexTexture` **证实 GXM 提供 vertex shader 纹理接口**（VTF 的 API 存在）；`sceGxmDrawInstanced` **证实 GXM 提供 instanced draw API**；但本机头文件没有给出 `indexWrap` 的详细语义、每实例属性/divisor、VTF 在 SGX543 上的性能/限制、uniform buffer 的最大字节数/vertex shader 常量上限。这些是**【待验证】**，不能凭 API 名称推断性能。
- `vita2d` 的 patched vertex/fragment program 只有预编译库/头文件（`work/libs/include/vita2d.h`、`libvita2d.a`）；工作区没有其 shader 源码。因此“每批一个 16-float WVP uniform”是已证实的调用事实；**shader 内部的寄存器、精度、uniform 布局、是否有额外 uniform，未在仓库源码中出现**。自定义 transform 表/每顶点索引方案必须以替换或扩展该 shader 为前提，具体工具链和常数限制待验证。

### 3.1.1 子线程 b54d6f04 的 GXM 能力补查（2026-12-21 23:3x）

- **上限/API**：`SCE_GXM_MAX_VERTEX_ATTRIBUTES=16`、`MAX_VERTEX_STREAMS=16`、`MAX_TEXTURE_UNITS=16`、`MAX_UNIFORM_BUFFERS=14`（`gxm.h:1285-1288`）。attribute 格式有 `U8/S8/U16/S16`（非归一化）与 `U8N/U16N`（归一化）；`U16` index 值须 `<64000`（头注释）。`SceGxmIndexSource` 有 `INDEX_16BIT/32BIT` 与 `INSTANCE_16BIT/32BIT`；有 `sceGxmDrawInstanced` 和 `sceGxmPrecomputedDrawSetParamsInstanced`，但本地头文件**没有 `instanceCount` 参数、没有说明 `indexWrap` 语义，也没有列出 `INSTANCE` shader semantic**（Vita3K 把 `indexWrap` 解释为每实例索引数，是第三方实现，非本地文档）。
- **Uniform buffer**：`sceGxmReserveVertexDefaultUniformBuffer`、`sceGxmSetVertexDefaultUniformBuffer`、`sceGxmProgramGetDefaultUniformBufferSize`、`sceGxmSetUniformDataF` 存在；**14 是 user UBO 数量上限，不是 14 个矩阵槽**；默认 UBO 与 14 个 user UBO 是不同 API 路径；头文件没有 default/user UBO 的最大字节数、最大矩阵数组元素数或动态索引能力说明。user UBO 的 `sceGxmSetVertexUniformBuffer(context,index,ptr)` 只接收指针，拷贝/生命周期语义未说明。
- **Vertex texture**：`sceGxmSetVertexTexture` 存在、最多 16 texture units；但本地可见纹理格式枚举中**没有 `F32F32F32F32`**；16-float 矩阵需 `F16F16F16F16`（4 次采样）、`F32/F32F32`（8/16 次）或多纹理；需点采样、无 mip、正确 texel 中心。SGX 架构支持 VTF 有第三方资料，SGX543+GXM 实际支持/性能未在本项目验证。
- **Shader 工具链**：`SceGxmProgram` 是已编译程序；`sceGxmProgramCheck` 和 shader patcher（Register/CreateVertex/CreateFragment）**不是源码编译器**，patcher 只链接已编译 GXP。本地 SDK 有运行时 `psp2/shacccg.h`（`sceShaccCgCompileProgram`、`SCE_SYSMODULE_SHACCCG=0x003E`），但本地 `vitasdk/bin` 未发现 `psp2cgc`/`vita-shader-compiler`，项目构建未链接 `SceShaccCg`，也未发现 `libshacccg.suprx`。**自定义 shader 是自定义表/索引方案的共同前置条件；现有项目没有这条链路。**
- **当前 `vita2d` texture program**：`vita2d_texture_vertex` 为 5×F32/20 B；上游 texture vertex shader 只有 `aPosition`、`aTexcoord` 和一个 `float4x4 wvp` uniform，fragment shader 为 `sampler2D`。因此**不能在现有 texture vertex program 上直接增加 transform index attribute**；只替换 vertex program 而继续使用现有 fragment program 不是已公开保证的兼容路径（fragment 创建时与 vertex GXP 建立了链接）；`vita2d` 公共头文件没有“替换内置 program”的公开 setter，项目通过 `_vita2d_*` 内部全局符号使用，属于内部 ABI 依赖。
- **数据成本**：当前 `Issue bytes` 为 `20*V + 2*I`（`Attribute` 20 B、U16 index）；`I ≤ 3×19,522 = 58,566`，所以 `V ≥ (807,851−117,132)/20 ≈ 34,536`。仅加 transform ID：U8 至少 +34.5 KB/帧（约 4.3%）、U16 至少 +69.1 KB/帧（约 8.5%）；每顶点完整 4×4 F32 矩阵（+64 B/顶点，stride≈84 B，约 4.2 倍）至少 +2.21 MB/帧（vertex 部分约 +320%，indexed 总缓冲约 0.81→3.0 MB+）。表项按 64 B/transform 另计，不计入 807,851。U8 表最多 256 项、U16 最多 65,536 项，越界风险需 CPU 侧保证。
- **批处理边界**：每批 transform 表只能减少“页内、同状态”的 transform 拆分；**不能解除 106 个页边界、纹理/depth/blend 拆分、容量限制和 66 个 legacy 提交**。per-frame 全局表需要改当前 128-Packet/2-lane 页流水线并处理双 worker 共享/同步，且不会自动跨页。`sceGxmDrawInstanced` 只对重复几何有意义；当前 8,519 calls/19,522 tris 平均约 2.3 tris/call，几何复用率未知，不能据此推断实例化收益。
- **收益上限**：即使 transform 表把 indexed 批数完全降回 147，GXM API 直接可省的也只有约 **3–4 ms**；它不删除 worker 的 raw 顶点翻译/裁剪/索引处理，也不解决 §2.0 的完整跨度解码 387k 线索。旧 147 是 CPU projection 路径，不能当成 GPU-WVP 表方案的同条件下界。
- **批内组织补充**：per-batch 表只能减少页内、同状态的 transform 拆分；不能解除 106 个页边界、纹理/depth/blend 拆分、容量限制和 66 legacy。per-frame 全局表要改 128-Packet/2-lane 页流水线并处理双 worker 共享/同步，且不自动跨页。`sceGxmDrawInstanced` 只对重复几何有意义；当前 8,519 calls/19,522 tris 平均约 2.3 tris/call，几何复用率未知。`Key.blend` 现有分组与 `issue` 不设置 additive blend 的矛盾必须先解决，否则任何“扩大批次”都可能把 blend draw 合到错误状态。

### 3.2 候选方案（只做技术比较）

#### A. 世界矩阵 CPU 预烘焙 + view/projection 仍由 GPU

- **技术路径**：worker 在 `RawStream` 输出后应用 `world`（或把 `world` 合并进蒙皮矩阵），`Key.transform` 改为 `screenScale*projection*view`；`Key` 不再含逐 draw 的 world；同帧 view/projection/viewport 一致时跨 world 的 draw 可合批；GPU 仍做 view/projection WVP（vita2d 现有 shader 可继续用）。
- **收益**：直接针对 transform Key 分裂；有可能把 499.2 个 indexed 批次降到接近旧 1.93 的 147/64 结构（是否达到取决于 texture/depth/blend/页/容量，不保证）。不增加新的 GXM shader 需求。**【合理推测】**
- **代价**：worker 增加 world 变换（每顶点 4×4），旧 CPU projection 48.5 ms 中的 world 部分被搬回 worker；worker 339 已经很高；可能抵消一部分 batching 收益。world 变换是否可与蒙皮合并、以及精度/裁剪等效性需要验证。**【合理推测】**
- **风险**：world 预烘焙改变顶点数值/裁剪边界；若蒙皮/骨架矩阵与 world 的乘法顺序不同，可能造成像素级差异；view/projection/viewport 改变时仍需 flush；透明/深度顺序不变（批次仍按原 draw 顺序）；**正确性风险中等**。
- **GXM 限制**：不需要新 shader/新 API；只改变 Key/worker；现有 16 属性/16 uniform 限制不构成额外限制。**【已证实】**
- **验证**：对同一帧比较 pre-bake world 与 GPU WVP 的最终屏幕顶点/深度/UV；统计 transform Key 分裂减少量；测 worker 增量与主线程 draw 减量。

#### B. 每顶点 transform index + 变换表（uniform buffer）

- **技术路径**：worker 在 Attribute 中增加 U8/U16 transform index（或独立 vertex stream/attribute），每个 transform 一个 4×4 矩阵；batch 内放置变换表；自定义 vertex shader 用索引读取表并做 `ortho*table[i]`；`Key` 去掉 transform，保留 texture/depth/blend/（其他状态）；CPU 仍保留 raw decode/蒙皮/index，GPU 做 WVP。
- **收益**：保留完整 GPU WVP；一个 batch 可包含不同 world/view/projection 的 draw（受表大小限制）；直接消除 transform Key 分裂；可能显著减少 499.2 的 Key 批次。**【合理推测】**
- **代价/限制**：需自定义 vertex shader（替换 vita2d 纹理顶点程序，可能还需适配 fragment/纹理/alpha），需要 shader 工具链、program 创建、uniform 布局、default uniform/uniform buffer 管理；`SCE_GXM_MAX_UNIFORM_BUFFERS 14` 已存在；GXM 头文件未给 uniform buffer 字节上限/动态索引限制（待验证）。Attribute 上限 16，现用 5 float + U8/U16 可行（属性数/带宽增加）。变换表要在每批上传/绑定，表大小×4×4 可能受 vertex shader 常量限制。
- **风险**：自定义 shader 的裁剪/深度/纹理/UV/半透明/alpha 必须与现 vita2d 完全一致；索引的有效范围、每批表大小、表项变换更新、GPU 动态索引性能；**高风险（正确性+兼容性+开发）**。
- **预期收益**：batching 减少；worker 339 不下降（raw/蒙皮/index 仍在 CPU）；GXM API issue 5.6 不变；30fps 仍受 worker 339/CPU 总量约束。**【合理推测】** 不能仅靠此方案解决 30fps。

#### C. 每顶点 transform index + vertex texture（VTF）变换表

- **技术路径**：把变换表放入 `SceGxmTexture`（1D/2D，float 4×4 置入 RGBA32F 或分块）；`sceGxmSetVertexTexture` 绑定；vertex shader 用逐顶点索引采样；`Key` 去掉 transform；保留 GPU WVP。
- **收益**：避免 uniform 表大小限制（表可更大）；同样可跨 transform 合批。**【合理推测】**
- **代价/限制**：VTF API 存在（`sceGxmSetVertexTexture`）；需自定义 shader；VTF 的延迟/带宽、SGX543 的 VTF 性能、纹理/缓存一致性未在本机验证；每顶点额外采样；纹理格式/像素打包开销；**待验证**。
- **风险**：VTF 性能可能成为新的 GPU 瓶颈；纹理表更新/缓存同步；自定义 shader 的 texture unit 占用（16 个 unit，当前 fragment 已用一个）；**高**。

#### D. 批内多 Transform 参数（per-batch table/per-instance）

- **技术路径**：把多个变换作为 uniform/uniform buffer/attribute 放在一个 batch；用 per-draw/per-instance 索引选择；若几何是同一网格，可用 instancing；当前 8,519 个 draw 几何彼此不同，实例化不能直接合并网格。
- **GXM**：`sceGxmDrawInstanced(..., indexWrap)` 存在；但头文件未给出每实例属性/divisor；`indexWrap` 语义（每实例索引/绕回）**待验证**；GXM 的 `sceGxmSetVertexUniformBuffer` 存在，可提供批级参数；本例的“合并”本质上仍是 per-vertex index 或 per-instance 参数。
- **收益**：若可做 per-instance 参数，可能把多个 draw 的提交压到一个 instanced draw；但游戏的不同几何使收益取决于能否把多个 mesh 合并；**【待验证】**。
- **风险**：GXM instancing 语义/限制、绘制顺序、状态切换、透明/深度、每实例数据上传；**高**。
- **开发成本**：中到高；若只用 per-vertex index（方案 B/C），instancing 非必需。

#### E. 排序/分组/多 WVP 画法

- **技术路径**：按 transform/texture 排序，或把同一 transform 的 draw 排在相邻；同一 draw 内不能多 WVP；多 WVP 需要多 `sceGxmDraw`，无法减少 draw 数；排序可能改变原绘制顺序。
- **收益**：减少状态/Key 切换的相邻性，但**不能**把不同 transform 合并为一个 WVP 批次；若只减少状态切换，收益有限。**【已证实/合理推测】**
- **风险**：绘制顺序改变影响深度/混合/透明；不推荐作为单独方案（但本报告不直接推荐任何方案）；**中**。

#### F. 其他：GPU 蒙皮/顶点解码、预重排、缓存

- **技术路径**：把 `RawStream` 的解码/蒙皮/索引生成移到 GPU（bone 矩阵表、权重/格式、vertex shader），或预计算/缓存多帧不变的变换/索引；可减少 worker 339，但与 batching 方案正交。
- **收益**：可能直接削减 339 的主要部分；需要先分解 worker 才能判断；**【待验证】**。
- **风险/成本**：PSP 原始顶点格式、骨骼/权重、蒙皮、裁剪、索引展开在 GPU shader 中的实现复杂；可能超出“保留 GPU WVP + batching”的范围；**高**。
- **注意**：2.16R 的 `RawStream` 已有 weighted/indices 计数；1.79 的分类（约 44.6% 带权）只能作为代理，当前 worker 339 未拆，不能据此定收益。

### 3.3 技术比较表

| 方案 | 保留 GPU WVP | 减 transform 拆批 | GXM 依赖/限制 | 开发成本 | 预期收益（基于现有数据） | 正确性风险 |
|---|---|---|---|---|---|---|
| A. world CPU 预烘焙 | 是（view/proj） | 是（world 不再进 Key） | 无新 API；现有 vita2d shader | 中（worker 加 world；Key/统计） | 可能显著减少 499 indexed；worker 增加；GXM issue 5.6 不变 | 中（精度/裁剪/矩阵顺序） |
| B. per-vertex index + uniform table | 是（完整） | 是 | 自定义 vertex shader；uniform buffer 14；uniform 大小/动态索引待验证 | 高（shader/工具链/纹理/fragment 适配） | 可能减少 transform Key 批次；worker 339 不变；30fps 仍受限 | 高 |
| C. per-vertex index + VTF table | 是 | 是 | 自定义 vertex shader；`sceGxmSetVertexTexture`；VTF 性能/格式待验证 | 高 | 同上；表容量更大但 VTF 新成本 | 高 |
| D. per-batch multi-transform/instancing | 是 | 是 | `sceGxmDrawInstanced` 存在；per-instance/indexWrap 语义待验证；游戏几何不同 | 中高 | 取决于实例化可用性；未知 | 高 |
| E. 排序/分组 | 是 | 否（不能合并不同 WVP） | 无新 API | 低中 | 仅状态切换/缓存局部性；有限 | 中（顺序/透明） |
| F. GPU 蒙皮/解码 | 是（可结合） | 否/间接 | 自定义 shader、骨骼/权重/格式；PSV 限制未知 | 很高 | 可能削减 worker 339；需先测量 | 高 |
| G. 每顶点完整 4×4 F32 矩阵（无表） | 是 | 是 | 6 attrs / 84 B stride；+≥2.21 MB/帧；仍要自定义 shader | 高 | 不依赖 UBO/VTF/动态索引；F32 精度；带宽/拷贝大增 | 高 |
| H. 固定 N 个 WVP + shader 分支（无动态表） | 是 | 是（小 N） | 自定义 shader；N 编译期固定；无动态数组索引 | 高 | 动态索引不可用时的小 N 替代；N 上限未知 | 高 |

**【结论（不推荐）】** 现有数据不足以证明任何单一方案能把 light 260.793 ms 或同帧 detail 约 439.15 ms CPU 降到 30 fps 预算（33.3 ms）；A 是唯一不换 shader 的 batching 方向，但会增加 worker 的 world 计算；B/C/D 保留 GPU WVP 但开发/验证成本高，且它们主要减少 Key/batch，**不直接减少 worker 339 的 raw 几何量**；F 才可能触及 worker 主体，但范围更大、风险更高。应先用 §2.4 计数器测出 worker 分项和逐 Key 分布，再做方案取舍。

## 4. 已证实事实 / 合理推测 / 待验证假设

### 4.1 已证实（源码/日志）
- 旧 1.93 以 `work/bench193` 为基线：`bench193/media188.cpp`（BridgeLab GeState + `pair.hpp`；permissive `draw_full`；1.93 未启用 `set_raw_vertices`，`DrawCall.vertices` 已是解码后的浮点顶点）；`bench193/pair.hpp` 的 `State`（961-966）无 transform；`pending` 768（1143-1155）；旧 CPU `game_projection`（`bench193/projection.hpp`）逐顶点 world/view/proj；旧 CPU `Vertex` 40 B → 送 GXM `TV` 20 B。`work/bench200` 是诊断/成对版本（State/768 同构、行号不同）。
- 旧 1.93 的 `screen_vertex` 只填 position/UV，color 为默认白；旧 through/legacy `State` 才保留 color。旧 additive 条件 `src=2,dst=10,fixed_destination=0xffffff`。旧路径未见显式 cull。
- 新 2.16R：`run216/psv_media.cpp:391-399/740-753`（`set_raw_vertices(true,false)`、permissive `draw_full`）；`gxm.hpp` 的 `Key` 含 4×4 transform（22-28）、`prepare` 算 `mapped=screenScale*proj*view*world`（43-53）、`safe`/boundary（54-118）、`issue` 用 `_vita2d_textureWvpParam`、`ortho*transform`、`sceGxmDraw`（140-157）；`RawStream` 在 CPU 解码/蒙皮（`raw.hpp:19-45`）；`Attribute` 20 B（`gxm.hpp:29`）。`eligible` 只覆盖 TriangleStrip、非 through、带纹理、全屏 scissor（78-84）；2.16R 仍保留 legacy `State`/pending 768（`measured_renderer.hpp:313-319`、518-529），66 legacy 是 IndexBatch 外路径；boundary fallback 仍在 IndexBatch 内、计入 499.2 indexed。
- 2.16R 的 0.422 ms `proj` 只包住主线程 legacy `draw_full` 的 `game_projection`（`measured_renderer.hpp:381`）；**worker 的 IndexBatch boundary fallback 没有 `frameprofile::c_projection` 计时，其时间在 worker 339.407 ms 内，2.16R 全部 CPU 投影不是 0.422 ms**。2.16R 565.2（全窗口）=499.2（六样本 indexed）+66.0（全窗口 offset）；8,519 calls；19,522 tris；worker 339.407；wait 167.254；issue 5.587；`draw` 227.101（light 全窗口；六样本 detail 227.288）；GE 260.793（light 全窗口；六样本 detail 266.997）。
- 2.14R light 408.881 / 2.15R light 417.550 / 2.16R light 260.793（六样本 detail 266.997）；2.15R 已经是 565 提交、IndexBatch、单 worker、GPU WVP，2.16R 新增双路 OrderedLanes 和页内 `prepare` 缓存（缓存只省矩阵乘法，不改变 Key 相等性，不减少 565）。旧 1.93（BridgeLab GeState）light 140.638/frame 271.357；2.14R 的 Cuga GeState + 同一 CPU 投影 light 408.881 是 GE 解析器差异的对照。GXM 头文件 API/限制（16/16/16/14；`sceGxmSetVertexUniformBuffer`/`sceGxmDrawInstanced`/`sceGxmSetVertexTexture`；vita2d WVP/default uniform）。
- `vita2d` 的 patched vertex/fragment program 只有预编译库/头文件（`work/libs/include/vita2d.h`、`libvita2d.a`），shader 内部源码/常数寄存器信息不在工作区；**每批一个 16-float WVP**是已证实的调用事实，shader 内部细节未核对。
- 2.16R 的 `Key`/`Attribute`/`issue` 无 per-draw color；但旧 CPU projection 的 `screen_vertex` 也把 color 置默认白，旧 through/legacy `State` 才保留 color；新 2.16R legacy `State` 也保留 color。**color 不是主变换路径上明确的新回归**。状态方面的明确差异是 blend：`Key` 有 blend 布尔但 `issue` 未显式设置；旧 additive `dst=10` 与新 `eligible` `dst=3` 条件不同；两条路径都未见显式 cull。这些是源码事实，实际画面影响待验证。
- **GXM 子线程 b54d6f04 最终核对**：当前 `vita2d` texture program 只有 2 attribute/1 stream/20 B/1 WVP，不能直接加 transform index；只替换 vertex program 而保留现有 fragment program 不是已公开保证的兼容路径；无公开 setter，项目用 `_vita2d_*` 内部 ABI。`SceGxmProgram` 是已编译程序，shader patcher 不是源码编译器；本地无 `psp2cgc`，项目未链接 `SceShaccCg`、无 GXP。GXM 16 attrs/16 streams/16 textures/14 user UBO；U8/U16 非归一化、U8N/U16N 归一化；U16 index <64000；**14 个是 user UBO 数量，不是 14 个矩阵槽**；默认/user UBO 最大字节、动态数组索引、user UBO 指针生命周期未在头文件说明。VTF 无 `F32F32F32F32`，F16×4 需 4 次采样、F32/F32F32 8/16 次，实际支持/性能未验证。`sceGxmDrawInstanced`/`SceGxmIndexSource` INSTANCE 存在，但无 `instanceCount`、`indexWrap`/`INSTANCE` semantic 本地无说明。数据成本：U8 ID +≥34.5 KB/帧（4.3%）、U16 +≥69.1 KB（8.5%）、每顶点全 F32 矩阵 +≥2.21 MB（约 0.81→3.0 MB+，4.2× stride）；表项 64 B 另计。**所有表/索引方案都需要自定义 GXM shader，这是共同前置条件。**

### 4.2 合理推测
- 2.16R 的主要新增 CPU 成本是 Cuga raw 几何/worker 339，而不是 GPU WVP；2.14R（同一 CPU 投影+Cuga GeState）light 408.881 vs old 1.93（BridgeLab GeState）140.638 支持“Cuga GeState/几何是主因”，但具体 decode/skinning/index 分项仍是推测。2.15R 的 GPU WVP+IndexBatch+单 worker 已经 565 提交且 light GE 417.550（甚至慢于 2.14R 的 408.881），进一步说明 GPU WVP/565 本身不是自动的 CPU 加速。
- **重大线索（子线程 23f71a09，待最终核对）：** 2.16R worker 疑似最大成本是完整跨度解码（8,519 draw span 387,335，2,111 稀疏 draw span 357,392 vs 13,063 actual，96% 浪费；1.79 sparse gather 43,006/约 44.9 ms）。若成立，transform Key/565 批是次级效应，稀疏 gather 是一个与 batching 正交且可能大得多的优化线索；但当前没有直接计时，不能把 387k 全部换算成 339 ms 或断言它是唯一主因。
- transform 是 499.2 indexed 批的主要拆批轴之一（≥257 页内额外批次只能来自 transform/depth/blend 等）；A 可能减少批次，B/C 可能消除 transform Key，但收益上限受 worker 339 和 30fps 限制。
- A 的 worker 增量可能抵消部分收益；B/C 的 GPU 成本/开发成本高；排序不能把不同 transform 合并为一个 WVP。
- worker 最终报告确认了操作量：8,445 eligible / 74 legacy / 66 legacy submits；1.79 的 43,006 顶点（44.886 ms）对比 2.16R 的 387,335 span（约 9×）；2,111 sparse 占 92.3% span/32.9% count；中间 Vertex 15.5 MB/帧、raw 5.59 MB + bones 3.27 MB、输出 0.808 MB；67,989 raw indices → 58,299 输出；106 页 79.7 calls/页；PC 455 批 vs 设备 499.2；vertex 容量 flush=0、index 容量 flush≤7。按操作量，全跨度解码最可能是最大单项，且其绝大部分是 1.79 会 gather 掉的未引用顶点——这是明确的转换额外开销，不是不可避免的图形工作；但阶段毫秒仍未知。
- GXM 最终核对：所有 transform 表/索引方案都需要自定义 shader；现有 `vita2d` program 只有 2 attribute/1 WVP；14 UBO 不是矩阵槽；VTF 无 F32×4；instancing 无 `instanceCount`/本地 `indexWrap` 语义；GXM API 直接收益上限约 3–4 ms；这些方案不能解决 387k 全跨度解码，也不能解除 106 页边界/66 legacy。

### 4.3 待验证假设 / 所需实验
- worker 各阶段耗时（需要 §2.4 计时）；精确 565 Key 分布（需要逐 flush Key 指纹/原因）；GPU 实际 vertex/raster/texture 时间（需要 GPU timestamp/计数器）。**重点验证 2.16R 387,335 span / 2,111 稀疏 draw 357,392 的完整跨度解码是否是 339.407 ms 的主要来源；需要每 draw raw_count/actual count/weighted span、Stage 计时、1.79 sparse gather 对照。**
- PC 1.86 的 frame 1799 F/G 行、1.79 sub185 的 43,006/44.9 ms 与 1.90 mix 分类需在最终子线程报告中复核；本文只把它们作为 lead，不当作最终定论。
- `sceGxmDrawInstanced` 的 `indexWrap`/每实例语义、GXM 是否提供 per-instance attribute；uniform buffer 最大字节/动态索引限制；SGX543 VTF 性能/格式；custom shader 工具链/程序创建/与 vita2d fragment 的等效性。
- 2.16R 的 blend/issue 状态缺口、旧 additive dst=10 与新 eligible dst=3 的语义差异，以及 color 在 through/legacy 与 indexed 路径的实际表现；旧 1.93 BridgeLab GeState 源码已定位（`bench193/media188.cpp`、`bench193/pair.hpp`），精确 GE−draw 的 light 31.3 仍为推导、detail 69.6 为实测；2.14R/2.16R 同窗口/同探针 A/B；`19,533` 旧值来源（1.73/1.84，非当前 1.91M/1.93）已确认。
- GPU WVP 的 CPU 收益只在旧 safe 路径的逐顶点主投影上成立（48.5→0）；2.16R 的 0.422 只是主线程 legacy `draw_full` 的计时，不能代表 worker boundary fallback 或 2.16R 全部 CPU 投影；GPU 成本/精度/裁剪结果仍需实测。
- **自洽性/下一步**：若照搬 1.79 的约 1.04 µs/顶点，387k≈403 ms > 339 ms；2.16R 每顶点成本更低或六样本 span 与 1.86 frame 1799 不同，不能把 387k 直接换算为 339 中的精确毫秒。最直接、最低成本的下一实验是在 PC 同代码做 **RawStream gather A/B**（只解码 d.indices 引用顶点 + remap 按引用集合）并保持 digest 一致；它能直接量化全跨度解码在 339 中的份额。其次才是页大小、单/双 worker、affinity、阶段计数器、eligible `upload_game`、wait 拆分和同帧 detail 输出。GXM 侧还需 VTF 支持/格式、uniform array 动态索引、per-UBO 字节上限、user UBO 生命周期、自定义 shader 工具链、`indexWrap`/实例语义、`Key.blend` 真机表现等验证。

## 5. 证据索引

- 旧 1.93 CPU 渲染器/State/pending/clip：**以 `work/bench193` 为准**：`bench193/media188.cpp`（BridgeLab GeState + `pair.hpp`；permissive `draw_full`；未启用 `set_raw_vertices`，`DrawCall.vertices` 已解码）、`bench193/pair.hpp`（`State` 961-966；`pending` 1143-1155；`game_projection::convert` 931/1005；`vita2d_draw_array_textured` 970-981）、`bench193/projection.hpp`；旧 `Vertex` 40 B（pos4/normal3/uv2/color4）→ `TV` 20 B。`work/bench200` 是 1.93 诊断/成对版本（`media200.cpp`/`pcge200.cpp`，State/768 同构、行号不同）。旧 1.93 GE 输入端是 BridgeLab GeState；2.14R/2.16R 的 GE 输入端为 Cuga `ge_state.cpp`/`run216/psv_media.cpp`。**旧 1.93 与 2.14R/2.16R 的 GE 解析器不同，这是 GE−draw 差异的主因；旧 1.93 的 31.3 ms light GE−draw 为推导值（light 帧不记录 draw），不是独立实测。**
- 新 2.16R：`work/cuga-psv/psv/run216/gxm.hpp`（Key 22-28；prepare 43-53；safe 54-77；append 96-136；issue 140-157）；`measured_queue.hpp`（Packet 15-29；Page 36-51；worker 85-88；consume 100-112）；`raw.hpp`（RawStream 19-45）；`measured_renderer.hpp`（draw/emit/fallback）；`psv_media.cpp`（GE entry/draw sink）。
- GXM：`work/vitasdk/arm-vita-eabi/include/psp2/gxm.h`（1285-1288；1591；1606-1638；1764-1786；1893）；`work/vitasdk/arm-vita-eabi/include/psp2/shacccg.h`（62-65；147-162）；`work/vitasdk/arm-vita-eabi/include/psp2/sysmodule.h`（89）；`work/libs/include/vita2d.h`（28-34；79-80）；`work/cuga-psv/psv/run216/build.ps1`（96）；`gxm.hpp:5-11,140-157`；`libvita2d` 上游 texture_v.cg/vita2d.c（2 attribute/1 WVP）；`work/cuga-psv/profiles/mhp2g/host/gpu/shaders/ge.vert`（Vulkan，不是 GXM）。
- worker 最终报告（23f71a09）：`work/pcgame/pr182skin/pr186.log`（1.86 frame 1799 F/G span）、`pr182lanes1/cuLanes.log`（8,445/74/66、1,677/12,021/2,604/1,416、67,989/58,299、455）、`pr182mix190/pr190count.log`（1.90 mix）、`bench185/results.log`（1.79 43,006/44.886 ms）、`bench200/pair.hpp`（旧全量 CPU 投影）；2.16R `auto216-20261221-1652/errors.log` 六帧 `[lanes]`/`[perf]`。**操作量已核对；worker 阶段毫秒仍无直接计时，2.0.1 的 11–24 ms 边界投影、403>339 等均为推导，不是实测。**
- 数据：`outputs/GE图形链分析.md` 第四版；`outputs/开发总报告.md` §267/§298/§312–§317；`work/GE-analysis-codex-handoff.md`；2.16R `auto216-20261221-1652/errors.log`；1.91M `work/mem191-20261221-121813/run1-errors.log`；1.93 `work/bench200/compare.log`、`vita93/auto.log`；PC `perf/budget.log`、`work/pcgame/pr182load1/cuLoad.log`、`pr182lanes1/cuLanes.log`、`pr182mix190/pr190count.log`；`work/count190` 的 1.79 分类。**子线程 23f71a09 的中间线索引用 PC 1.86 frame 1799 F/G（span 387,335/5,588,434 B、weighted 181,056、稀疏 357,392/13,063）、1.79 sub185（43,006/44.9 ms）、1.90 mix、PC shadow 455 批与 1,677 safe=false（cut_refs 12,021/cut_out 2,604/1,416 空）；这些尚待最终子线程报告逐行复核，本文按“重大线索/待验证”收录。**
- 本补充只读；未改代码、未部署 PSV、未操作 PSV。PPM/`candidate.bin` 与 494 MB 原始候选记录未检查；GPU 实际时间、565 逐 Key、worker 分项仍是缺口。
