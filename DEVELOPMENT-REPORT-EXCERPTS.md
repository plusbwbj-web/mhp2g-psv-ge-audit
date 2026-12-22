# Development Report Excerpts

Sections §267, §298–§301, §312, §314, §315, §317, §319 and the 23:2x correction from `outputs/开发总报告.md` (2026-12-21).

**2026-12-22 update:** the latest §320–§323 (gather A/B/C, SceShaccCg device failure, B/GPU-first blocked) are not copied here in full (the internal report is excluded by `PUBLISHING.md`); see `FOLLOWUP-20261222.md`, `GATHER-AB-REPORT.md`, and `GPU-FIRST-B-PLAN.md`.


## 267. 1.93 手动多场景实测，村庄约为角色列表四倍帧时

work/bench200/ 下 manual、stages、w*.log。START 1138，○ 1376。第 1568 帧截图自身 456.141 ms 已排除。连续窗口按 calls、帧范围、帧数、平均/P95 ms、fps、平均 GE ms 列出（含探针，P95 取上整秩）。

- 1220 已有角色列表 1729–2304，576 帧 69.691/79.833，14.349 fps，GE 31.886。
- 1227 确认 2529–3040，512 帧 71.550/82.268，13.976 fps，GE 32.018。
- 1163 后续 3217–3568，352 帧 59.757/70.024，16.735 fps，GE 27.475。
- 1128 过渡 3793–3872，80 帧 42.037/53.780，23.789 fps，GE 21.468。stages.py 到达校验时已自动变为 12，守卫停止发键；后续只读快照证实自动进村，未再按键。
- 8519 村庄 4129–4672，544 帧 277.346/313.508，3.606 fps，GE 150.855。476 轻量帧平均 272.333，GE 145.926，呈现 13.294；68 详细帧 312.436，GE 185.356，draw 109.645 含投影 48.769、纹理 17.565；解释 76.108，Other 20.178，等待 13.858 含于呈现 14.045。主线程音频 0.741。没有村庄独立解码计时。

1220/1227 详细帧新增探针 ABBA 18/16 组，GE 额外均值 2.624/2.661 ms，墙钟 +2.199/−2.303 有波动。原始解码区间 7.592/7.627，空读对 0.848/0.849，非净独占。close193 安全关闭 4805 帧、无 stall、可写。1.93 仅诊断。下一方向验证相机变化下的跨帧 GE 输入完全相同率，勿按输出哈希跳画。

## 298. 1.91M 村庄同窗基线与用户操作的只读采集

work/cuga-psv/psv/perf/stats.py 对 work/mem191-20261221-121813/run1-errors.log 帧 2160–2280 计算，baseline.json 保留数值。121 帧原始均值 281.533 ms，P95 313.837，最大 677.378。排除截图 2218 和下一帧，103 轻量帧 272.792 ms（3.666 fps），P95 276.838，GE 148.712，GE 外 124.080，呈现 13.575、音频提交 0.749。16 详细帧 313.618，GE 185.749，解释 74.275，余下 53.594（含呈现和埋点，import 含 GE，不能相加）。详细与轻量差 40.826 ms，非独占探针开销。单独消去 GE 且其余不变最多约 8.06 fps，不能据此预测新架构。1.91M 选人无同级 perf，1.93 历史选人/确认 14.35/13.98 fps 只供参照。12:29 仅有 1.91M 设备证据，用户观察待确认，2.x 未上机。

perf/observe.py OUT 由用户开始测试时启动，Ctrl-C 或本地 OUT/STOP 结束。只读 FTP 首次实测见 D:/psv-AR-fp/ro-check-*，旧会话 SESSION END 1，486 帧 detached。check_observe.py 离线通过，快照、截断、半行、旧图排除、列表变化 PPM。FTP 列表时间精度有限，不能保证同分钟同名覆盖可见，未请求抓帧。任务尚未开始。

## 299. 2.15 图形工作线程的矩阵与裁剪共用变换，三轮固定时钟回放通过

独立 work/cuga-psv/psv/perf/prepare.py、gxm.hpp、queue.hpp、ab.hpp、results.py、arm.ps1。对同一命令页只准备连续完全相同的 world/view/projection/viewport 变换，共用裁剪矩阵与屏幕矩阵，逐次检查边界，不复用任何跨帧顶点。原 2.15 与实验版对相同原始输入页按 ABBA 交错执行，逐页比较绘制状态、矩阵字节、索引和含 UV 的属性，保留完整 CPU 裁剪路径。work/pcgame/pr182pages1–3 各 1989 帧/38778 页，cross*.log 与 vfixnew1 均为 1224509d…，差异 0。未重编 629 单元。

results.log 每列为均值/中位/P95，单位 ms。PC 村庄 1701–1899 三轮均值 5.088→4.737、5.172→4.810、5.189→4.843，各 195/199 帧更快，读钟空测约每帧 0.0056。选人 1200–1250 约 0.608–0.617→0.545–0.568，后续确认窗口 1350–1400 约 0.604–0.643→0.547–0.591，首轮确认 P95 0.7479→0.7478 基本持平。只含工作线程页翻译，双执行、非整帧，不能套算 PSV。ARM 单独编译 pages.o SHA256 AAD46FC8FAF01AA874025501BE2ADDC62FF63FE4BA50F8653EAD815E45A8E563，text 69960→69858。未打包或部署。

## 300. 只在 PC 检查压缩装载体积，2.x 尚不能部署

使用既有 bridge.velf 与本机 VitaSDK vita-make-fself -s -c，未重新链接。D:/psv-AR-fp/size-probe/214.self 和 215.self 分别 32,219,672 和 32,219,652 字节，较原 94,919,992 减少 66.06%。perf/size.py、size.log 对两个文件分别逐段解压，检查流尾、零填充、长度、程序头及与原 SELF 的代码、数据、重定位完整字节一致。RX 57,598,440、重定位 37,308,072 字节均未减少，未证明启动峰值或加载兼容，仍超过实测小传输范围。未上传，不能作为性能改善。

## 301. 两路几何翻译按序提交，PC 三轮及双倍负载对照通过

work/cuga-psv/psv/perf/lanes.py、lanes.hpp、lane_renderer.hpp 将 128 条命令的快照页轮流交给两个独立工作线程，最多 4 页。只读各自输入副本，按原序回收，所有 GXM 调用留在所有者线程，沿用同步与音频排空。新增一个工作线程及两页峰值内存待测，未绑定固定核。ARM lane_arm.ps1 单编译 lanes.o 为 569ACFBFE632C6D873547136D0B3BAF6833543831052B9E7ECC5FB5C9037B4BC，text 70430 B。未链接/部署。

pr182lanes1–3 各 1989 帧含 UV 命令流不变，逐帧串行和并行属性摘要一致。laneresults.log 在相同输入组内交错比较共享矩阵优化后的单路和双路，含复制、翻译和等待，回调仅计数，未计 GXM。选人 1200–1250 均值 0.780–0.855→0.651–0.683 ms，确认 1350–1400 0.748–0.795→0.578–0.618，村庄 1701–1899 三轮 6.229→4.918、6.323→4.928、6.709→5.337，P95 6.731→5.385、7.190→5.548、7.463→5.994。单路/双路页数深度也有差异，不能将改善全归于核心数。

stress.py 在独立 PC 回调里将每组输入重复两次，未驱动游戏进入任务。pr182load1 全流一致。budget.log 单倍 6.765→5.459 ms，双倍 11.118→8.384，P95 12.358→9.519，双倍所有者等待 8.075→5.220，工作线程占用时间之和 9.323→10.156，与等待重叠。带读钟、主机负载波动和模拟回调。按纹理地址估计，村庄 106 页约 499 个索引批次、约 840 kB 每帧，双倍 169 页约 974 批次、1.68 MB。不是任务模拟或 GPU 观测，未证明 30/60 fps。

## 312. 2.16R 真机性能：选人 14.4 fps、村庄 3.07 fps，低于 1.91M，未达 30 fps

设备于 16:52 重新上线，2.16R 证据已回读至 `work/cuga-psv/psv/ar7/auto216-20261221-1652`：bridge 75,470 B、errors 89,472 B、startup 15,353 B、tests 11,313 B、5 张 PPM 各 1,566,735 B，另有 `session.json` 和 PNG 转换。PPM 1200 为角色选择，1800/1989 为雪村；确认没有进入任务、没有雪山顶双怪战斗。11 个自动套件全部 `RESULT PASS failures=0`，`GXM renderer detached after 1989 frames`，`[boot] stopped ... ARM replay frame limit`。

- **选人**（低调用 `[scene]`；200–1651 为选人段）：1200–1250 共 7 个采样，均值 69.544 ms（14.379 fps），P95 79.253 ms；1200–1400 共 26 个，66.699 ms（14.993 fps），P95 77.464，GE 41.288，音频 7.185，约 1,220 调用/4,318 三角形/109 提交；1350–1400 共 6 个，61.785 ms（16.185 fps）。1.93 历史选人 14.35 fps 可作参照，2.16R 没有显示出相对该参照的实质性选人提升；用户 12:29 看到的“选人改善”基线是 1.91M（未确认 2.x 会话），不能当作 2.16R 的成绩。选人未达 30 fps。
- **村庄**（1701–1899）：`[perf]` 共 199 帧，排除抓帧 1800/1801；light 325.826 ms（3.069 fps），P95 349.184，raw 328.466，max 730.219；GE 260.793，GE 外 65.033，present 15.215，audio 0.630。详细帧 330.810 ms，draw 227.101，tex 1.777，proj 0.422。1.91M 同窗 light 272.792 ms（3.666 fps），GE 148.712，GE 外 124.080。2.16R 村庄比 1.91M 慢 53.034 ms（约 19.4%），帧率低约 16.3%；2.16R 的 GE 比 1.91M 高 112.081 ms，GE 外低 59.047 ms。2.16R 解释器回退为 0，1.91M 详细 interpreter 74.275 ms；新 GXM/几何路径的 GE+draw 增长超过解释器收益。
- **几何线程**（1701–1899 的 6 个 `[lanes]` 样本）：两路工作线程 196.334 + 143.073 ms，主线程等待 167.254 ms，issue 5.587 ms；每路 53 页、合计约 565 提交、499 indexed 批次、807,851 字节/帧。仅几何翻译工作合计约 339 ms/帧；8,519 调用/19,526 三角形，约 40 µs/调用。自动套件里的简单 GXM 基准仍约 60 fps，瓶颈是游戏内大量小绘制调用和 CPU 几何/提交，不是 GPU present（15 ms）或 audio（0.6 ms）。
- **内存**：2.16R 入口 user=218,103,808 B（208 MiB）；f60–f1980 保持 user=195,035,136 B（186 MiB），cdram 71,303,168 B（68 MiB），phycont 27,262,976 B，无 OOM。比 1.91M 少约 54 MB 可用内存，但 186 MiB 余量仍为正；2.x 内存门槛通过，不是当前性能瓶颈。
- **可行性**：以 2.16R 实测，村庄 3.07 fps 到 30/60 fps 需约 9.8/19.5 倍，选人 14.4 fps 到 30 fps 需约 2.1 倍；即使把村庄 GE 全去掉，GE 外 65 ms 也只约 15.4 fps，仍高于 33.3 ms。2.16R 测量版本身不能达到 30 fps。下一步仅剩 2.14R CPU 投影参考与 2.15R GXM/WVP 的同自动回放对照，用来确认是否还有更快的 2.x 变体；若没有，需对 CPU 几何/绘制提交做架构级改造，不能靠小补丁达到目标。当前不宣称任务地图、雪山顶双怪或 60 fps 达标；1.91 仍是产品。

**18:00 回应用户质疑“为什么还是这么差、是否真的换了架构”。** 结论：执行/移植层确实换了（629 AOT 单元、PSV 宿主、GXM/WVP、双路几何、1.91 回退；2.16R 解释器 0 对 1.91M 74.275 ms；PC 1989 帧位精确），但决定帧率的渲染热路径没有换成 GPU-first：2.16R 仍由 CPU 做几何翻译/裁剪，GXM 主要做提交，8,519 调用/565 提交、两路几何 196+143 ms、GE 260.793 ms、present 15.215 ms，GPU 大部分时间在等。旧 1.91M 村庄 272.792 ms、GE 148.712 ms；2.16R 村庄 325.826 ms、GE 260.793 ms，反而慢 19%。所以“换架构”目前只兑现了兼容/执行层，没有兑现性能；2.16R 是测量版，不是优化成品，不能作为任务验收版。30 fps 村庄需约 9.8 倍；即使 GE 归零，GE 外 65.033 ms 已超过 33.3 ms；60 fps 仅 present 15.235 ms 就基本不现实。下一步若 2.14R/2.15R 也没有更快变体，必须做 GPU-first 渲染器（顶点变换/投影/裁剪进 GXM shader/VBO、合批/实例化压缩 8,519 次调用，AOT 保留游戏逻辑），停止在当前 CPU 几何+GXM 提交层做小优化。

## 314. 2.14R CPU 投影参考真机：自动测试 PASS，但选人 11.0 fps、村庄 2.10 fps，是最慢变体

2.14R 自动测试 1989 帧完成，`RESULT PASS failures=0`；1.91 已恢复，真实存档双读校验通过。证据在 `work/cuga-psv/psv/ar7/auto214-20261221-1741`：bridge 76,211 B、errors 80,952 B、startup 15,526 B、tests 11,313 B、5 张 PPM 各 1,566,735 B；PPM 1200/1380/1662/1800/1989 与自动输入一致，无任务。2.14R 没有 `[lanes]` 记录，只有 `[scene]` 207 条、`[perf]` 323 条、`[memory]` 33 条。

- **选人**：1200–1250 均值 90.712 ms（11.024 fps），P95 101.043；1200–1400 89.038 ms（11.231 fps）；1350–1400 86.931 ms（11.503 fps）；GE 约 62–67 ms，音频约 5 ms，约 1,220 调用/4,318 三角形/128 提交（与 2.16R 同输入）。
- **村庄 1701–1899**：light 477.094 ms（2.096 fps），全帧 481.573 ms（2.077 fps），P95 508.873，max 884.744；GE 413.691，draw 14.375，tex 2.239，proj 6.239，present 15.775，audio 0.631。`[perf]` 中 `calls=9338`；内存 f1980 为 user 195,035,136/cdram 71,303,168，与 2.16R 相当。
- **横向对比**：2.14R 选人 11.0/村庄 2.10，2.16R 14.4/3.07，1.91M 村庄 3.67；GE 依次 413.7/260.8/148.7 ms。2.14R 的 CPU 投影参考最慢；2.16R 的 GXM+双路是目前 2.x 最快，但仍低于 1.91M。2.15R（GXM/WVP）正在测，是最后一组对照。上述不改变 §312 的架构判断：当前层到不了 30 fps，仍需 GPU-first 渲染器。

18:22–18:24 设备状态异常：只读读到当前 `ux0:app/BRCG00001/eboot.bin` 为 6,016,482 B，与 1.93 旧架构大小相符（不是 1.91 的 5,910,768，也不是 2.16R 的 32,216,892）；此时 2.15R 已暂存但尚未切换。18:24:33 2.15R run 的 1.91 基线匹配重新读到 5,910,768 并通过，随后正常进入 2.15R 自动测试。因此 1.93 是瞬时/用户侧安装状态，2.15R 测试未覆盖它。历史 §267 记录 1.93 村庄 light 271.357 ms（3.685 fps）、选人 14.35 fps；也就是说 2.16R（3.07 fps）目前还慢于 1.93 旧架构。若用户确认 6,016,482 B 的 1.93 是其安装的，需保留该包；1.91 本地仍完整。

## 315. 2.15R GXM/WVP 真机：村庄 2.065 fps，慢于 2.14R；全部基线收齐，2.x 最好 2.16R 仍输旧 1.93

2.15R 自动测试 1989 帧 `RESULT PASS failures=0`；日志已回读至 `auto215-20261221-1912`（bridge 76,952 B / errors 80,792 B / startup 15,699 B / tests 11,313 B）。5 张 PPM 因 FTP 数据通道超时未取到，不影响 `[scene]`/`[perf]` 数值。2.15R 恢复 1.91 时读取 32 MB app 超时，切换未执行；当前设备 app 为 2.15R（32,418,521 B），`.verified191` 实际是 1.93（6,016,482 B），1.91（5,910,768 B）只剩本地；flags 为空、真实存档未动、启动已 `gxm-finalized`。

- 选人 1200–1250：85.140 ms（**11.745 fps**），P95 94.801；1200–1400 83.081 ms（12.036 fps）；1350–1400 80.001 ms（12.500 fps）；GE 约 57–62 ms，音频 3.5–4.6 ms，约 1,220 调用/4,318 三角形/129 提交。
- 村庄 1701–1899：light **483.869 ms（2.065 fps）**，全帧 484.148 ms，P95 505.974，GE 418.083，draw 47.842，tex 0.220，proj 0.052，present 13.321，audio 0.634；内存 f1980 为 user 195,035,136/cdram 71,303,168。
- 全部基线：村庄 1.93 **3.685** > 2.16R **3.07** > 2.14R **2.10** > 2.15R **2.065**；选人 2.16R **14.4** ≈ 1.93 **14.35** > 2.15R 11.7 > 2.14R 11.0。2.15R 单独的 GXM/WVP 没有改善村庄，反而略慢于 2.14R；2.16R 的 IndexBatch/双路把村庄从 418 ms 降到 260 ms，但仍慢于旧 1.93 的 140 ms GE / 271 ms 全帧。
- 结论：全部 2.x 基线（2.14R CPU、2.15R GXM/WVP、2.16R GXM+双路）已收齐；**2.x 最好 2.16R 3.07 fps，仍低于旧 1.93 3.685 fps**；30 fps 村庄需 8–10 倍，当前架构不可达。下一步只在 A（1.93 GE 渲染器 + Cuga AOT/4 核混合）与 B（PSV-native 渲染器重写）中选，不再跑 2.x 基线；1.91 恢复待 FTP 数据通道恢复。

20:15 恢复尝试结果：2.15R 已成功退存为 `.retired215`，1.93 退存为 `.retired193user`，但上传的 1.91 在回读校验时被 1.93（6,016,482 B）取代；`.verified189` 也从 5,941,788 B 变成 6,047,314 B。结论是用户侧正在安装/切换 1.93，主代理停止再次覆盖。当前 1.91 与 1.89 仅本地完整；2.15R 数据完整；A/B 选择与 1.93 保留与否待用户确认。

## 317. GE 图形链分析（用户 21:24 指令；先不修改代码）

用户要求 DeepSeek Harness 与 Codex 共同追踪 PSP GE 入口、每帧图形链、GE 命令类型与耗时、8,519 调用/565 提交/两路几何，并重点回答 260ms GE 中多少是不可避免的图形工作、多少是转换额外开销。**只分析，不改代码。** Codex 额度受限（2026-12-27 06:03），未启动；主代理启动三条只读子线程（图形链/调用来源、耗时与额外开销、GE 命令类型与 PC 命令流），三条均已返回并合入第四版报告。Codex 独立复核交接在 `work/GE-analysis-codex-handoff.md`。

第二轮结论（耗时子线程）：2.16R `[perf] ge` 260.793ms 是主线程 CPU GE 时间 = `[lanes] wait` 167.254 + GXM issue 5.587 + 主线程其余 87.952；两路 worker 339.407ms 在另两个线程；主线程+worker CPU 等效 432.946ms；`[perf] draw` 227.101ms 含 wait+issue，不是 GXM 提交。旧 1.93 同游戏 GE 140.638ms/全帧 271.357ms（1.91M GE 148.712/帧 272.792）是已知最快参照，不是下界。2.16R 相对旧 GE 的墙钟额外为 **120.155/112.081ms（占 260.793 的 46.1%/43.0%）**；CPU-time 额外 292.308ms；总 CPU 比旧全帧多 161.589ms。present 15.215ms 是 display/GPU wait/swap（GXM BENCH 12–2048 三角形均约 16.68ms/60Hz），**GPU 真实工时未单独测量**；不能把 15.2ms 当作纯 GPU 工时。2.15R 已经启用 IndexBatch+单路 worker+GPU WVP；2.16R 新增双路 OrderedLanes+页内矩阵缓存；2.15R light GE 417.550 比 2.14R 408.881 略慢，2.16R light GE 260.793 是合并结果。30fps：2.16R 325.826ms 需 9.78x，1.93 271.357 需 8.14x；GE=0 保留 GE 外 65.033 仍只有 15.38fps；GE 降到 140.638+65.033=205.671ms 仅 4.862fps；即使去掉 2.x 额外也不足 30fps，60fps 不可达。GE 命令类型精确计数、565 提交的 Key/状态分布、worker 内部分项仍为待第三条子线程/只读重放的缺口；未改代码、未部署、未任务测试。

第三轮结论（图形链/565 子线程）：全 1,989 帧 `sceGeListEnQueue` 仅 3,978 次（约 2 次/帧）；8,519 = 1 clear + 8,518 content 的 GE PRIM→DrawCall。565.2 GXM submits = **499.2 indexed flush + 66.0 legacy submit**；`Issue` 5.587ms 只覆盖 499.2 indexed，66 legacy 未单独计时；565 不是唯一状态数。1.93/1.91M/2.14R 同 8,519 calls/19,544 triangles/147 submits；2.15R 起 565 提交，2.15R detailed draw 380.872ms，2.16R 双 worker 227.101ms（−153.771ms）。147→565 的结构原因是 raw/GPU WVP 把 4×4 transform 放进 IndexBatch Key，世界/视图/投影/视口变化必须拆批；不是 2.16R 双 worker 引入。2.14R/2.15R 报告是 199 帧（含 1800/1801），2.16R 是 197 帧；197 帧 light：2.14R 474.738、2.15R 481.444、2.16R 325.826。现有 PC 诊断（1.83/1.93 帧 1800）8,453 条带、55 非带、11 through；6,346 indexed strip/2,107 非 indexed；2.16R 无 PRIM subtype 计数；纹理 key 重算约 108 次/帧；无 matrix/state opcode 计数。第三子线程仍在补 GE 命令类型/PC 命令流；唯一 Key 精确分布仍未测量。

第四轮结论（GE 类型/PC 子线程）：8,519 是 GE `PRIMITIVE(0x04)` 被接受后的 DrawCall；全运行约 2 个 list/帧；1 clear+8,518 content；1.91M 三角形 19,544、1.93 19,534–19,551、2.16R 19,509–19,530；**19,533 来自 1.73/1.84 旧日志，不是当前 1.91M/1.93 自动窗口**。565.17 = 499.17 indexed + 66.0 fallback；旧 147 批次复算：64 种 state 组合、91 状态段、56 同状态相邻、14 个 768 顶点满批、59 纹理、depth function 7/1 133/14、depth write 119/28、additive 5、颜色 5、纹理尺寸 77/52/9/7/1；旧 State 不含 transform，按最终屏幕顶点跨 transform 合批。新 2.16R：106 页、53 eligible 段、499.3 indexed；页/段边界约 106、纹理 miss ≤108、index 容量 ≤28、vertex 容量 0，**页内额外批次至少约 257 个来自 transform/depth/blend 等 Key**；565 逐 Key 精确分布不可得，需要新增只读计数器或保留 DrawCall 流重放（本轮不改代码，未做）。GXM API：旧 147 次约 2.5046ms；新 indexed 499 次 5.587ms + 66 fallback 估算约 0.7ms，总约 6.3ms；147→565 的 API 差额最多约 3–4ms，不是 227ms。现有日志无 GE opcode 直方图；texture/matrix/state/transfer 精确计数不可得。2.15R 到 2.16R 的 draw 380.872→227.101ms；worker 196.7/143.0、wait 167.5、sync=0；两路只并行 draw sink 后的几何，不并行 GE 解析/状态机；`Key.blend` 存在但 `issue()` 未见显式设置，需核对。未改代码、未部署、未任务测试。

## 319. GE 图形链补充调查（旧 1.93 CPU Projection / 新 2.16R GPU WVP / Worker / GXM）

用户要求基于已完成的 GE 图形链分析做一轮只读、源码级的补充调查；未改代码、未部署、未进行新架构实现、未操作 PSV。补充报告 `outputs/GE图形链分析-补充报告.md` 已写。三条只读子线程与后续 worker/GXM 最终线程均已返回。

**已核对的关键点：**
- 旧 1.93 基线是 `work/bench193/media188.cpp`（BridgeLab GeState + `pair.hpp`，permissive `draw_full`，未启用 raw；`DrawCall.vertices` 已是解码浮点）；旧 `State` 无 transform，CPU 逐顶点投影，最终屏幕空间 TV 20 B，`pending` 768，147 提交/64 state；CPU Vertex 40 B。`bench200` 是诊断/成对版本。
- 新 2.16R 是混合路径：`eligible` 仅 TriangleStrip/非 through/带纹理/全屏 scissor；仍保留 legacy `State`/pending 768（66 legacy 提交）；IndexBatch boundary CPU fallback 仍在 499.2 indexed 内。`[perf] proj` 0.422 ms 只覆盖主线程 legacy `draw_full`，不覆盖 worker 的 boundary CPU fallback；2.16R 全部 CPU 投影不是 0.422 ms。
- GPU WVP 确实省掉旧主路径的 48.5 ms CPU projection，但 2.16R 主要新增 CPU 成本是 Cuga raw 几何/worker 339.407 ms：2.14R（同一 CPU 投影 + Cuga GeState）light GE 408.881，旧 1.93（BridgeLab）140.638，2.16R light GE 260.793 + worker 339.407（旧混合值 432.946；六样本 detail 同帧 owner+worker 约 439.15）；2.15R 已经 565 提交/单 worker/GPU WVP 且 light GE 417.550 反而慢于 2.14R。
- 旧 CPU projection 也把非 through 路径 color 置默认白；旧 through/legacy State 才保留 color，新 2.16R legacy State 也保留；color 不是主变换路径上明确的新回归。明确状态差异是旧 additive dst=10 与新 eligible dst=3，且新 `issue()` 未显式设置 blend；两条路径都未见显式 cull。`vita2d` shader 只有预编译库/头文件、无源码；每批一个 16-float WVP 已确认。
- Worker 最终：eligible 8,445 / legacy 74→66；raw 8,508=6,397 normal+2,111 sparse+11 through；1.86 frame 1799 span 387,335（非 through 387,311）/raw 5,588,434 B/weighted 181,056；2,111 sparse span 357,392 vs 13,063 count（92.3% span/32.9% count，约 96% 未引用）；1.79 sub185 gather 43,006/44.886 ms → 2.16R ≈9×；weighted 应用 412,084；中间 Vertex 15.5 MB，owner raw 5.59 MB + bones 3.27 MB + indices 79 KB，输出 807,851 B；67,989→58,299；boundary 1,677/1,416 empty/12,021 cut_refs/2,604 cut_out；106 页、79.7 calls/页；PC 455 vs device 499.2；vertex 容量 flush 0、index ≤7。339.407 无子计时；`work_us` 含抢占；`wait_us` 覆盖所有 consume；`tex`/`proj` 仅 legacy；`Key.blend` 未在 issue 设置。403>339 只是自洽性检查；下一步最低成本实验是 PC `RawStream gather` A/B（未做）。
- GXM 最终：所有表/索引方案需自定义 shader；当前 `vita2d` program 2 attr/1 stream/1 WVP、无公开 setter、fragment 已链接；无本地 psp2cgc/未链接 SceShaccCg/无 GXP；16/16/16/14，14 是 user UBO 数不是矩阵槽；U8/U16 非归一化、U8N/U16N 归一化、U16 index <64000；default/user UBO 字节上限/动态数组索引/指针生命周期未说明；VTF 无 F32×4（F16×4 4 采样/F32 8/F32F32 16）、支持/性能未验证；`sceGxmDrawInstanced` 无 `instanceCount`、本地无 `indexWrap`/INSTANCE semantics；数据成本 U8 +34.5 KB/U16 +69.1 KB/+2.21 MB per-vertex matrix（0.81→3.0 MB+）；GXM API 最多省约 3–4 ms；表方案不解除 106 页/66 legacy，也不解决 387k span。**不推荐任何方案**。
- 旧 1.93 以 `bench193/media188`（BridgeLab GeState + pair）为基线；2.14R 是同一 CPU 渲染器 + Cuga GeState；2.15R 已经 565/417.550；2.16R 双 worker/矩阵缓存 light 260.793、六样本 detail 266.997。19,533 来自 1.73/1.84 旧日志，不是当前 1.91M/1.93 自动窗口。
- 30/60 fps 结论不变；GPU 实际工时未测；`present 15.215` 不是纯 GPU。

**23:2x 口径校正（子线程 23f71a09 逐帧复核）：** 六样本（1728/1760/1792/1824/1856/1888，全为 detail=1）的 `[perf]` 均值是 ge 266.997/draw 227.288/tex 1.781/proj 0.416；260.793/227.101/1.777/0.422 是 light/全窗口值，不是同一帧集。`260.793−167.254−5.587=87.952` 混用了 light GE 与六样本 wait/issue；同帧 `266.997−167.254−5.587=94.156`；六样本主线程有效约 99.74（旧 93.539），owner+worker 约 439.15（旧 432.946）；对旧全帧 271.357 差约 +167.79（旧 +161.589）；wait/issue/worker 归属不变。`565.2` 是全窗口、`499.2` 是六帧 indexed、`66.0` 是全窗口 legacy 偏移；`565.2=499.2+66` 只是量级关系；`807,851 B` 是六帧均值。未改代码、未部署、未操作 PSV；PSV 仍为 1.93；Codex 额度待 2026-12-27 06:03。
