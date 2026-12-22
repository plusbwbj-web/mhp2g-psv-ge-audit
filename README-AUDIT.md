# GE Graphics-Chain Audit Package — MHP2G PS Vita Port

Prepared: 2026-12-22 14:00 Asia/Shanghai (latest follow-up update)  
Prepared by: DeepSeek Harness (main agent + original three read-only analysis threads + worker/GXM final threads)  
Audit target: independent verification by Grok cloud (the original handoff was written for Codex; Codex quota is unavailable until 2026-12-27 06:03)

## 0. Latest update — 2026-12-22 (read `FOLLOWUP-20261222.md`)

- Gather A/B/C: output-consistent (digest `8866260707618551390`; four output bins SHA-256 `1224509D3BF59E6C852AC8BF691F0B3C6C0E00AEA2DBB4242B47B0FC1C853212`; `raw` mismatch 0); stage-off lane −25.6% / stress −16.6%; stage-on Page −50.6% / raw −61.5%; gather is a **CPU fallback**, not the 30 fps architecture. New: `GATHER-AB-REPORT.md`, `source/cuga-psv/psv/perf/*`, `logs/gather-AB-*`.
- **SceShaccCg device test failed**: `shacc.log` = `start`, `module rc=-2141581312` (i.e. `sceSysmoduleLoadModule(SCE_SYSMODULE_SHACCCG)` failed, hex `0x805A1000`); then `sceShaccCgGetVersionString` hung; `compile` not reached; `shaccgxm.log` 0 bytes. **B/GPU-first custom-shader path is blocked by `libshacccg.suprx`**; local SDK headers/stubs ≠ device runtime. §2's “no local SceShaccCg link” is superseded (the local header/stub exists; the device module load fails). New: `GPU-FIRST-B-PLAN.md`, `source/cuga-psv/psv/shacc/`, `shaccgxm/`, `logs/shacc-device.log`, `logs/shaccgxm-device.log`, `dist/SHACC*.vpk`.
- A (1.93 GE + GE-outside) ≈ 4.862 fps; **no validated 30 fps path**; 60 fps no. The 9-star task was not entered. The device BridgeCheck app was restored to 1.91 (`02df9a0f…`); 1.89/local 1.93/saves/ISO/card/volume untouched.
- The full internal `outputs/开发总报告.md` §320–§323 and `work/agent-context.md` are not included, per `PUBLISHING.md`; the public reports/evidence are here.

## 1. What the user asked

The user requested a read-only analysis, **without modifying code**, of the MHP2G PS Vita port (2.16R measurement build):

1. Trace from the PSP GE command entry point.
2. Reconstruct the complete per-frame graphics chain.
3. Count different types of GE commands.
4. Measure vertex transform, clipping, batching, data copies, and GXM submission.
5. Find the source of the 8,519 calls per frame.
6. Map the 565 submissions to graphics states and draw batches.
7. Analyze the task partitioning and synchronization of the two geometry lanes.

The central question: **in the current GE time, how much is genuinely unavoidable graph/GPU work, and how much is extra overhead caused by the chosen low-efficiency conversion path?**

The follow-up round (2026-12-21 23:xx) is the **supplement**: old 1.93 CPU projection vs new 2.16R GPU WVP, the worker 339.407 ms decomposition, and PSV GXM transform-table/batching capabilities. It remains read-only; no code/device changes.

## 2. Current DeepSeek Harness conclusions (to be independently verified — not presumed correct)

- 2.16R village light frame 325.826 ms / 3.069 fps. The six `[lanes]` samples are detail frames 1728/1760/1792/1824/1856/1888; their `[perf] ge` mean is **266.997 ms** (light/full-window mean is 260.793 ms). Per-frame: wait for workers 167.254 ms, indexed GXM issue 5.587 ms, owner remainder 94.156 ms, main effective 99.743 ms; two workers 196.334 + 143.073 = 339.407 ms; six-sample owner+worker CPU equivalent **≈439.15 ms**. The earlier 87.952 / 93.539 / 432.946 mixed light GE with six-sample detail values and is superseded; wait/issue/worker attribution is unchanged. See `GE-ANALYSIS-SUPPLEMENT.md` top correction and §2.0/§2.0.1.
- `present` 15.215 ms is display/GPU wait/swap, not a pure GPU workload measurement; GPU actual vertex/raster/texture time is unmeasured. Old 1.93 GE 140.638 ms / frame 271.357 ms, 1.91M GE 148.712 ms / frame 272.792 ms are the fastest known PSV references, **not theoretical lower bounds**.
- 8,519 = 1 clear + 8,518 content GE PRIM→DrawCall, not `sceGeListEnQueue` calls. 565.2 = 499.2 indexed flush + 66.0 legacy submit; 2.15R already had 565; old 1.93 had 147. 2.15R detailed draw 380.872 → 2.16R 227.101. The structural reason is raw/GPU-WVP putting the 4×4 transform into the IndexBatch Key; old 1.93 CPU-projected to screen-space vertices and batched by texture/depth/color.
- Worker final: eligible **8,445** draws; 74 legacy draws → 66 legacy submits; raw 8,508 non-through = 6,397 normal indexed + **2,111 sparse** + 11 through. 2.16R decodes the full span: 1.86 PC frame 1799 F 387,335 vertices (raw 5,588,434 B, weighted span 181,056). The 2,111 sparse draws have span 357,392 but only 13,063 actual count (92.3% of span, 32.9% of count; ≈96% unreferenced). 1.79 `sub185` with sparse gather decoded 43,006 vertices (44.886 ms); 2.16R ≈9×. Intermediate `Vertex` 15.5 MB/frame; owner raw 5.59 MB + 8,508×384 B bones 3.27 MB + indices ~79 KB; indexed output 807,851 B. 67,989 raw indices = 55,695 safe + 12,021 boundary cut_refs + 273 non-eligible; output 58,299 = 55,695 + 2,604. Boundary 1,677 (1,416 empty). 106 pages at 79.7 calls/page; PC single global IndexBatch 455 vs device 499.2; vertex-capacity flush 0, index-capacity ≤7. **No worker stage timings; the full-span decode is the strongest candidate, not a measured ms split.**
- GXM final: all transform-index/table schemes require a custom GXM shader. Current `vita2d` texture program has only 2 attributes, 1 stream, 1 WVP; no public setter, fragment is linked to the vertex GXP. `SceGxmProgram` is compiled; patcher is not a source compiler; no local `psp2cgc`, no `SceShaccCg` link, no GXP. GXM has 16 attributes/16 streams/16 texture units/**14 user UBOs** (not 14 matrix slots); U8/U16 non-normalized, U8N/U16N normalized; U16 index <64000. VTF API exists but visible formats have **no F32×4** (F16×4 needs 4 samples; F32/F32F32 need 8/16); `sceGxmDrawInstanced` has no `instanceCount` and local header does not define `indexWrap`/INSTANCE semantics. Data costs: +34.5 KB U8 / +69.1 KB U16 per frame; per-vertex full F32 matrix +2.21 MB (0.81→3.0 MB+). GXM API gain ≤3–4 ms; table schemes do not remove 106 page boundaries, 66 legacy, or the 387k span. **No scheme is recommended.**
- Old 147-batch distribution (derived from `candidate.bin`, too large to include): 64 state combinations, 91 state runs, 56 same-state adjacent, 14 at the 768-vertex cap, 59 textures, depth function 7/1 = 133/14, depth write 119/28, additive 5, colors 5, texture dimensions 77/52/9/7/1. New 2.16R: 106 pages, 53 eligible segments, 499.3 indexed; texture misses ≤108, index-capacity ≤28, vertex-capacity 0; page-internal ≥~257 transform/depth/blend batches. Exact per-Key distribution is not recorded.
- GXM API: old 147 ≈ 2.5046 ms; new 499 indexed issue 5.587 ms + 66 legacy estimated ≈0.7 ms ≈ 6.3 ms; 147→565 API difference ≤~3–4 ms, not 227 ms.
- 30/60 fps: 2.16R needs 9.78× / 19.55×; even GE=0 with 65.033 ms GE-outside gives 15.38 fps; GE at 140.638 + 65.033 = 205.671 ms / 4.862 fps. 60 fps unreachable in this architecture.
- No GE opcode histogram, no per-Key unique state count, no separate GPU time, and no worker stage split exist. The supplement adds operation counts and a specific full-span-decode hypothesis; these need stage timing or an A/B (`RawStream gather` vs current) to become measured cost.

## 3. Package mapping

| Package path | Original project path / content |
|---|---|
| `GE-ANALYSIS-SUPPLEMENT.md` | `outputs/GE图形链分析-补充报告.md` (latest supplement) |
| `GE-ANALYSIS-REPORT-v4.md` | `outputs/GE图形链分析.md` (fourth version + fifth correction) |
| `DEVELOPMENT-REPORT-EXCERPTS.md` | `outputs/开发总报告.md` sections §267, §298–§301, §312, §314, §315, §317, §319 and the 23:2x correction |
| `CODEX-AUDIT-HANDOFF.md` | `work/GE-analysis-codex-handoff.md` (updated handoff) |
| `ENGINEERING-REPORT.md` | `outputs/工程报告.md` |
| `GROK-AUDIT-PROMPT.md` | Prompt for the Grok cloud audit |
| `source/cuga-psv/psv/run216/*` | Active 2.16R renderer/timers, `gxm.hpp`, `measured_renderer.hpp`, `measured_queue.hpp`, `projection.hpp`, `meter.hpp`, `frame_profile.hpp`, `psv_media.cpp` |
| `source/cuga-psv/psv/run215/*`, `run214/psv_media.cpp` | 2.15R/2.14R comparison |
| `source/cuga-psv/psv/raw.hpp`, `perf/lanes.hpp`, `perf/measured_queue.hpp` | Raw decode/skinning, OrderedLanes, PC lane queue |
| `source/cuga-psv/profiles/mhp2g/host/gpu/ge_state.cpp`, `.hpp`, `triangle_indices.hpp` | Cuga GE parser/state machine, strip/fan expansion |
| `source/cuga-psv/profiles/mhp2g/host/gpu/shaders/ge.vert` | Vulkan reference shader (not a GXM shader) |
| `source/cuga-psv/psv/run216/build.ps1` | 2.16R build (links `-lvita2d`, no SceShaccCg) |
| `source/bench200/pair.hpp` | Old 1.93 CPU-projection renderer (`State` has no transform) |
| `source/bench185/*` | 1.79 CPU decode/sparse-gather reference (`pair.hpp`, `media185.cpp`, `pcge185.cpp`, `frame_profile.hpp`, `analyze.py`) |
| `source/bench200/pair.hpp` + `source/bench185/*` | Old path evidence: full CPU projection vs 43,006-vertex sparse gather |
| `source/vitasdk/.../gxm.h`, `shacccg.h`, `sysmodule.h`; `source/vita2d.h` | GXM/Shader/Program limits; no source compiler; current vita2d program |
| `logs/216-errors.log` | 2.16R `[perf]`, `[lanes]`, `[scene]`, `[split]`, HLE counts |
| `logs/216-tests.log`, `216-bridge.log`, `216-startup.log` | Same 2.16R run (tests include the 60 Hz GXM bench) |
| `logs/215-errors.log`, `214-errors.log`, `191M-errors.log` | Other PSV baselines |
| `logs/193-compare.log`, `193-w8519.log`, `193-auto.log` | Old 1.93 evidence |
| `logs/pc-budget.log`, `pc-cuLanes.log`, `pc-cuLoad.log`, `pc-pr190count.log` | PC batch/stress evidence (old) |
| `logs/pc-pr186.log`, `pc-cuPages.log` | New worker evidence: 1.86 span F/G, 1.86 PC pages |
| `logs/bench185-results.log`, `bench185-vita79-auto.log` | 1.79 sparse-gather/decode reference |
| `logs/bench200-stats.log`, `count190-mix.log` | Old path stats; 1.90 mix classification |
| `MANIFEST.md` | File list, sizes, SHA-256 |
| `PUBLISHING.md`, `publish-audit.ps1` | How new audit files are added |
| `dist/GE-CODE-AUDIT-PACKAGE-20261221b.zip` | Previous package; older ZIP retained |
| `FOLLOWUP-20261222.md` | **Latest** follow-up: gather A/B/C, SceShaccCg device failure, B/GPU-first blocked, 30 fps status |
| `GATHER-AB-REPORT.md` | `outputs/Gather顶点解码-AB阶段B-C报告.md` (gather A/B/C full report) |
| `GPU-FIRST-B-PLAN.md` | `outputs/PSV-GPU-first-B方案.md` (B/GPU-first design/feasibility) |
| `source/cuga-psv/psv/perf/*` | gather A/B/C, stage timers, dump exporter (`raw.hpp`, `gxm.hpp`, `ab.hpp`, `lanes.py`, `stress.py`, `lanes.hpp`, `stress.hpp`, `dump.py`, `dump_media.*`, …) |
| `source/cuga-psv/psv/shacc/`, `shaccgxm/`, `ar7/` | SceShaccCg test sources/build/trial/restore, BridgeCheck probe flow |
| `logs/gather-AB-*` | gather A/B/C PC logs (final/stage/stress A/B) |
| `logs/pc-pr182dump*`, `logs/pc-pr182load1/…`, `logs/pc-pr182lanes1/…` | B microbenchmark dump logs + 1.82/2.16R PC baseline logs |
| `logs/shacc-device.log`, `logs/shaccgxm-device.log` | SceShaccCg device test logs (module rc / 0 bytes) |
| `dist/SHACC-SceShaccCg-test.vpk`, `dist/SHACC-GXM-test.vpk` | Exact SceShaccCg test packages |
| `dist/B-microbenchmark-frame.bin` | 315-packet/8,519-draw B microbenchmark frame (BMD1) |
| `source/vitasdk/arm-vita-eabi/lib/libSceShaccCg*.a`, `liblibScePiglet*.a` | VitaSDK SceShaccCg/Piglet stubs |

Large logs are LZMA-compressed (`*.log.xz`); `gather-AB-stressstageA/B` are split into `.part00`/`.part01` (<1 MB each) to fit the GitHub API. Concatenate the parts then `xz -d` (or `7z x`). The uncompressed originals remain in the local project. Affected: `gather-AB-*`, `pc-pr182dump*`, `pc-pr182load1`, `pc-pr182lanes1`.

## 4. Deliberately not included

- `work/pcgame/pr182lanes1/candidate.bin` — 493,837,800 bytes; too large. Old 147-batch table is derived from it; `logs/pc-cuLanes.log` has the baseline row. The gather A/B/C four output bins (470.96 MB each), the `pr182dump*`/`pr182final*`/`pr182stress*` `baseline.bin`/`candidate.bin` are likewise excluded; the corresponding logs, digest, report and `b_frame.bin` are included.
- The full internal `outputs/开发总报告.md` §320–§323 and `work/agent-context.md` are excluded per `PUBLISHING.md`; `FOLLOWUP-20261222.md`, `GATHER-AB-REPORT.md`, `GPU-FIRST-B-PLAN.md` and the sources/logs above are the public record.
- PPM screenshot sets — visual evidence, not needed for timing/source audit; available separately.
- The full `outputs/开发总报告.md` (now ~459 KB) and `work/agent-context.md` — only relevant sections are included; internal working logs are not part of the public audit package. If the user explicitly asks to publish them, that is a separate decision.
- No API keys, credentials, PSV/save data, or real-save/ISO card content.

## 5. Constraints and caveats

- 2.16R is an automatic 1,989-frame replay of selection/snow-village; it is **not** the 9-star “two monsters from hell” task. No task FPS result exists.
- 2.16R village window 1701–1899: 197 perf frames (173 light / 24 detailed), excluding screenshot frames 1800/1801. 2.14R/2.15R reports used 199 including 1800/1801; same-197-frame light: 2.14R 474.738, 2.15R 481.444, 2.16R 325.826.
- 2.16R **light vs detailed**: six `[lanes]` samples are detailed (`[perf]` ge 266.997, draw 227.288, tex 1.781, proj 0.416); light/full-window means are ge 260.793, draw 227.101, tex 1.777, proj 0.422. Do not subtract detailed wait/issue from light ge. The old 87.952/432.946 are superseded.
- `texture` and `projection` timers cover only the legacy/fallback path; the eligible 8,445 `upload_game` and the 1,677 worker boundary `game_projection`/clip are not covered by `tex`/`proj`; `proj` is not the total CPU projection cost.
- `work_us` is process time (includes preemption), not per-thread CPU time; `wait_us` covers all `consume()` waits (push backpressure, legacy `flush_indexed`, end), and some may be in `present`; `finish_gpu` is before the GE timer.
- `Key.blend` exists but `issue()` does not visibly set additive blend; legacy `submit()` does. This is a state-coverage gap to audit. Both paths show no explicit cull.
- `present` 15.215 ms is display/GPU wait/swap; GPU vertex/raster/texture time is unknown. Do not present it as required GPU work.
- The full-span decode 387,335 vs 1.79's 43,006 is confirmed as **operation counts** from PC logs (1.86 frame 1799; 1.79 sub185), not as a PSV stage-time measurement. The inference “likely largest” is explicitly labeled; the 403>339 self-consistency check is not a measurement.
- `vita2d` shader source is not in the workspace (precompiled `libvita2d.a` + header); the 2-attribute/1-WVP description is from upstream libvita2d; the WVP call in `gxm.hpp` is confirmed.

## 6. Audit instructions

Read `GROK-AUDIT-PROMPT.md`, then verify independently. Do not assume the DeepSeek report is correct; check the original logs/source. Where a claim is derived rather than measured, say so. Where a measurement is missing, say what would be needed and why it matters. Do not propose code modifications as if they were implemented.
