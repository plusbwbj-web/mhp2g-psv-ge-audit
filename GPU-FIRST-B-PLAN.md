# PSV GPU-first/B 方案：PSV-native GLES/GL + SceShaccCg 自定义 shader

2026-12-22；基于开发总报告 §312/§315/§317/§319/§320/§321、2.14R/2.15R/2.16R 真机基线、顶点 gather PC A/B/C。  
结论先行：**当前 CPU 几何+GXM 提交层（A/2.16R 及 gather）无法达到任务地图 30 fps；B（GPU-first，PSV-native）是唯一 30 fps 候选，但仍需同时解决 GE 外 65 ms 与 AOT/HLE，30 fps 是原型目标而非承诺；60 fps 不乐观。**  
本文件是设计/可行性报告，不是性能承诺；未改 PSV 源码、未部署、未进任务、未改真实存档/ISO/卡/音量；PSV 仍 1.93。

## 1. 基线（已测，不重跑）

- 2.16R 村庄：light 325.826 ms（3.069 fps），GE 260.793 + GE 外 65.033；worker 339.407 ms（translate sum）；8,519 draw / 19,526 tri / 约 565 提交；主线程等待 167.254 ms。
- 1.91M 村庄：272.792 ms（3.666 fps），GE 148.712 + GE 外 124.080；1.93 历史村庄 271.357 ms/3.685 fps。
- 2.14R 选人 11.0 fps / 村庄 2.10；2.15R 选人 11.7 / 村庄 2.065；2.16R 选人 14.4 / 村庄 3.07；均未达 30。
- GE 归零的 2.16R 仍约 65 ms → 约 15.4 fps；30 fps（33.3 ms）要求 GE 归零后 GE 外还要降到 <33 ms，且 GPU 端不成为新瓶颈。
- CPU 几何的 gather A/B/C：输出一致；PC worker Page 5.1257→2.5342 ms/帧（-50.6%），raw 4.0597→1.5620（-61.5%）；PSV 2.16R worker 339.407 投影 56–172 ms（80 ms 在区间，需 PSV stage 实测）。gather 是 CPU 几何路径的补充/回退，不是 30 fps 解。

## 2. 工具链（本次新核实）

- 本地 VitaSDK：`psp2/shacccg.h` + `libSceShaccCg_stub.a` + 系统模块枚举 `SCE_SYSMODULE_SHACCCG=0x003E`；`liblibScePiglet_stub.a` 存在（PSV 官方 GLES 模块 ScePiglet）。
- 社区参考：Pigs-In-A-Blanket 是 ScePiglet/SceShaccCg 的 GLES2 包装；vitaGL 是社区 GL 库；两者都可在运行时编译 shader。离线 psp2cgc/GXP 仍缺，但不再是阻塞。
- 最小真机测试已构建并**实际运行**（2026-12-22，用户授权主代理用 probe 流程测；设备 app 已还原 1.91 `02df9a0f…`）：
  - `shacc` 编译测试：`shacc.log` 为 `start`、`module rc=-2141581312`（即 `sceSysmoduleLoadModule(SCE_SYSMODULE_SHACCCG)` 失败，十六进制 `0x805A1000`）；随后 `sceShaccCgGetVersionString` 卡死，未进入编译。
  - `shaccgxm` 测试：同理卡死，`shaccgxm.log` 0 字节；未进入 `vita2d_init`/GXM 绘制。
- **结论：本地 SDK 有 `shacccg.h`/stub ≠ 设备运行时可用。PSV 上 SceShaccCg 系统模块加载失败，运行时自定义 shader 路径未通；B/GPU-first 的前置不成立。** 需在 PSV 的 `ur0:data/` 或系统提供 `libshacccg.suprx`；本机尚未确认/安装，未上传。工具链未验证前不把 B 当可行路径。

## 3. B 的架构

1. **渲染 API 层**：优先 `ScePiglet`（PSV 官方 GLES，本地 stub；Pigs-In-A-Blanket 的 GLES2 包装可参考）或 `vitaGL`；保留 `SceGxm` 直写作为最小/控制路径。选型在原型中按 draw 提交/GPU 时延比较，不预设。
2. **顶点与骨骼**：游戏 raw 顶点（PSP vertex_type）/骨骼矩阵直接上传；自定义 vertex shader 做 object→clip、蒙皮、纹理坐标；GPU 端完成 2.16R worker 现在在 CPU 做的 raw decode/skin/transform。这样消除 worker 339 ms 中的 raw decode/skin/transform 大头（PC gather 只能减少一部分）。
3. **合批/实例**：8,519 draw、约 565 提交、106 page 的现状需压到 GPU 友好的批次。vitaGL/Piglet 的 VBO/instancing（或 SceGxm 的 instancing/VTF）承载每页多 draw；目标不是继续优化 565 个 CPU 小批次，而是把每页的变换参数/骨骼矩阵作为实例/uniform，减少 CPU 每 draw 提交。
4. **CPU 侧**：保留 629 AOT/4 核；解释器已为 0；CPU 只负责 guest 逻辑、HLE、上传/提交、present/audio。2.16R GE 外 65 ms（present 15.2、audio 0.6、其余约 49）仍要压到 <33 ms；这是 B 能否达到 30 fps 的决定项之一，不能只看 GPU。
5. **回退/安全**：1.91/1.89 回退字节与真实存档/ISO 只读约束不变；2.x 装载/回滚门槛仍适用（§307–308 的 33.2 MB 探针已覆盖压缩输入量级；瞬时峰值未直测）；新 B 包仍需独立加载/回滚验证，不批量上传、不修卡、不重启主机。
6. **内存**：B 的顶点/骨骼/实例缓冲上 GPU 后，CPU 侧中间 Vertex 15.5 MB、owner raw 5.59 MB、bones 3.27 MB 的峰值需重新核算；187/208 MiB 余量可作上限参考，但必须真机测 B 的峰值。

## 4. 30/60 fps 可行性（先给结论，不无限投入）

- **A（1.93 GE 渲染器 + Cuga AOT/4 核混合）**：1.93 GE 140.638 + 2.16R GE 外 65 ≈ 205 ms → 约 4.9 fps；即使 GE 外继续降，CPU GE 140 仍是 9.8× 的缺口。A 只能作为对照/回退，不满足 30 fps 架构上限。
- **B（GPU-first）**：GE 迁移到 GPU 后，CPU 的 339 ms worker + 260 ms GE 应大幅下降；但 GE 外 65 ms 仍在，30 fps 要求它 <33 ms。**B 单独也不够；B + AOT/HLE/present/其他 GE 外优化才有 30 fps 的可能。** 60 fps（16.7 ms）现实上不乐观。
- 当前没有 B 原型实测，不能宣称 30 fps；能给出的是：A 架构上限不够；B 是唯一候选；30/60 的真实上限要由 B 原型 + GE 外降耗真机数据决定。

## 5. 原型阶段（拟）

1. 用户设备跑 `shacc.vpk` / `shaccgxm.vpk`，确认 SceShaccCg + GXM 自定义 shader；若失败，先修工具链，不进入 B。
2. 最小 B 原型：一个页面/一组 draw 的 GPU 蒙皮+自定义 shader + 实例化，与 CPU 路径同帧对比；验证像素/顶点结果、GPU/CPU 时延、内存。
3. 全量 B 渲染器：GE 命令→B 的 GLES/GL 路径；565 提交/106 page 的合批；raw/bones 上传；1.91 回退；内存/加载/回滚。
4. 30 fps 评估：B GE 时延 + GE 外（present/audio/AOT/HLE）是否 <33.3 ms；若 GE 外仍 >33，先砍 GE 外，不把问题全归 GPU。
5. 只有 B 候选真机 30 fps 可行性有数据后，才通知用户做村九星“来自地狱的兄弟”验收；不进入/代打任务。

## 6. 决策与复核

- **当前状态（2026-12-22 真机测试后）：B 被 `SceShaccCg` 模块加载失败阻塞**（`shacc.log`: `module rc=-2141581312`，随后 `GetVersionString` 卡死；`shaccgxm.log` 0 字节）。A（1.93 GE + Cuga AOT）约 4.9 fps，也达不到 30 fps；gather 只是 CPU 几何回退。**当前没有已验证的 30 fps 可行路径；60 fps 不乐观/无。** 继续 B 的前置是解决 `libshacccg.suprx`（`ur0:data/`或系统来源/许可），未解决前不再重复设备测试。
- 本地设计/可行性不等于设备可用；此前“GPU-first 工具链阻塞解除”的措辞过强，以开发总报告 §323 为准。
- Codex 未启动（额度 2026-12-27 06:03）；Grok 已复核部分不再交 Codex；本方案为本地设计/可行性，需要独立复核时按用户分工安排。
