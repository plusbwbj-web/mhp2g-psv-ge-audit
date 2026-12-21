# GE Graphics-Chain Audit Package — MHP2G PS Vita Port

Prepared: 2026-12-21 22:52 Asia/Shanghai  
Prepared by: DeepSeek Harness (main agent + three read-only analysis threads)  
Audit target: independent verification by Grok cloud (the original handoff was written for Codex; Codex quota is unavailable until 2026-12-27 06:03)

## 1. What the user asked

The user requested a read-only analysis, **without modifying code**, of the MHP2G PS Vita port (2.16R measurement build):

1. Trace from the PSP GE command entry point.
2. Reconstruct the complete per-frame graphics chain.
3. Count different types of GE commands.
4. Measure vertex transform, clipping, batching, data copies, and GXM submission.
5. Find the source of the 8,519 calls per frame.
6. Map the 565 submissions to graphics states and draw batches.
7. Analyze the task partitioning and synchronization of the two geometry lanes.

The central question: **in the current 260 ms GE time, how much is genuinely unavoidable graph/GPU work, and how much is extra overhead caused by the chosen low-efficiency conversion path?**

## 2. Current DeepSeek Harness conclusions (to be independently verified — not presumed correct)

- 2.16R village light frame 325.826 ms / 3.069 fps; `[perf] ge` 260.793 ms is **main-thread CPU**, not GPU:
  - wait for geometry workers: 167.254 ms
  - indexed GXM issue CPU: 5.587 ms
  - main-thread remaining (GE parsing, texture, capture/copy, batching): 87.952 ms
  - two geometry workers (separate threads): 196.334 + 143.073 = 339.407 ms CPU
  - main + worker CPU equivalent: 432.946 ms
- `present` 15.215 ms (and GPU-completion wait about 15.4 ms) is display/GPU wait/swap, not a pure GPU workload measurement; GXM BENCH is about 16.68 ms/frame at 12–2048 triangles (60 Hz cadence). **Actual GPU vertex/raster/texture time is not separately measured.**
- Old 1.93: frame 271.357 ms, GE 140.638 ms (detail draw 109.304, projection 48.495, texture 17.487, interpreter 76.246). 1.91M: frame 272.792 ms, GE 148.712 ms. These are the fastest known PSV implementations, **not theoretical lower bounds**.
- 2.16R GE is 120.155 ms (vs 1.93) / 112.081 ms (vs 1.91M) above the known fastest GE, i.e. 46.1% / 43.0% of 260.793 ms. CPU-time difference 432.946 − 140.638 = 292.308 ms is **not** the GE wall difference.
- 2.15R already had raw vertices, IndexBatch, single worker, GPU WVP and 565 submissions; 2.16R added dual OrderedLanes and page-internal matrix caching. 2.15R detailed draw 380.872 ms → 2.16R 227.101 ms; 1.93 submits 147.
- 8,519 = 1 clear + 8,518 content GE PRIM→DrawCall, not `sceGeListEnQueue` calls. Over 1,989 frames `sceGeListEnQueue` is 3,978 calls (~2/frame). 19,522.7 average triangles (sample 19,526). 1.91M triangles 19,544; 1.93 19,534–19,551; **19,533 comes from older 1.73/1.84 logs**, not the current 1.91M/1.93 automatic windows.
- 565.2 total GXM draws = 499.2 IndexBatch indexed flushes + 66.0 legacy/fallback submits. It is not 565 unique states. The 5.587 ms `Issue` timer covers only the 499.2 indexed submissions; the 66 legacy GXM calls are not separately timed and lie in the draw remainder.
- Old 1.93/1.91M/2.14R: 8,519 calls, 19,544 triangles, 147 submissions. 2.15R is the point where 565 takes effect. The structural reason is the 4×4 transform in the IndexBatch Key (world/view/projection/viewport changes force batches); old 1.93 did CPU projection and batched by screen-space texture/color/depth without transform.
- Old 147-batch distribution (derived from `candidate.bin`, which is too large to include): 64 state combinations, 91 state runs, 56 same-state adjacent batches, 14 batches at the 768-vertex cap, 59 textures, depth function 7/1 = 133/14, depth write on/off = 119/28, additive 5, colors 5, texture dimensions 77/52/9/7/1. The old State has no transform. New 2.16R constraints: 106 pages, 53 eligible segments, 499.3 indexed batches, texture misses ≤108, index-capacity flushes ≤28, vertex-capacity 0, and **at least about 257 page-internal extra batches must come from transform/depth/blend Key changes**. The exact per-Key distribution is not recorded.
- GXM API: old 147 submits ≈ 2.5046 ms; new 2.16R 499 indexed issue 5.587 ms + 66 fallback estimated ≈0.7 ms ≈ 6.3 ms total. The 147→565 GXM-API difference is at most about 3–4 ms, **not 227 ms**.
- 2.16R GE 260.793 ms is to 30 fps (33.3 ms) 7.82× the budget; frame 325.826 ms needs 9.78×; 1.93 frame 271.357 ms needs 8.14×. Even GE=0 with current GE-outside 65.033 ms gives 15.38 fps; GE at 140.638 ms + current GE-outside 65.033 ms = 205.671 ms / 4.862 fps. 60 fps is not reachable in this architecture.
- No GE opcode histogram, no per-Key unique state count, no separate GPU time, and no worker sub-splits exist in the current logs. These require new read-only counters or retaining/replaying the DrawCall stream; the user prohibited code changes.

## 3. Package mapping

| Package path | Original project path / content |
|---|---|
| `CODEX-AUDIT-HANDOFF.md` | `work/GE-analysis-codex-handoff.md` (primary audit handoff) |
| `GE-ANALYSIS-REPORT-v4.md` | `outputs/GE图形链分析.md` (DeepSeek fourth version) |
| `DEVELOPMENT-REPORT-EXCERPTS.md` | `outputs/开发总报告.md` sections §267, §298–§301, §312, §314, §315, §317 |
| `ENGINEERING-REPORT.md` | `outputs/工程报告.md` |
| `GROK-AUDIT-PROMPT.md` | Prompt for the Grok cloud audit |
| `source/cuga-psv/psv/run216/*` | Active 2.16R renderer, `psv_media.cpp`, `frame_profile.hpp`, `meter.hpp`, `gxm.hpp`, `measured_renderer.hpp`, `measured_queue.hpp`, `vita_renderer.hpp`, `projection.hpp` |
| `source/cuga-psv/psv/run215/*` | 2.15R `psv_media.cpp`, `gxm.hpp`, `vita_renderer.hpp`, `queue.hpp` |
| `source/cuga-psv/psv/run214/psv_media.cpp` | 2.14R mode switch (`set_raw_vertices(false,false)`) |
| `source/cuga-psv/psv/raw.hpp`, `source/cuga-psv/psv/perf/lanes.hpp`, `source/cuga-psv/psv/perf/measured_queue.hpp` | Raw vertex decode/skinning, OrderedLanes, PC lane queue |
| `source/cuga-psv/profiles/mhp2g/host/gpu/ge_state.cpp`, `ge_state.hpp`, `triangle_indices.hpp` | Cuga GE command parser/state machine and strip/fan expansion |
| `source/bench200/pair.hpp` | Old 1.93 renderer batching/state code (no transform in old State) |
| `source/cuga-psv/psv/lane_media.hpp` | Candidate record format (old 147 distribution) |
| `logs/216-errors.log` | `work/cuga-psv/psv/ar7/auto216-20261221-1652/errors.log` (2.16R `[perf]`, `[lanes]`, `[scene]`, `[split]`, HLE counts) |
| `logs/216-tests.log`, `216-bridge.log`, `216-startup.log` | Same 2.16R run (tests include the 60 Hz GXM bench) |
| `logs/215-errors.log` | `auto215-20261221-1912/errors.log` at the project root |
| `logs/214-errors.log` | `work/cuga-psv/psv/ar7/auto214-20261221-1741/errors.log` |
| `logs/191M-errors.log` | `work/mem191-20261221-121813/run1-errors.log` |
| `logs/193-compare.log`, `193-w8519.log`, `193-auto.log` | `work/bench200/compare.log`, `w8519.log`, `vita93/auto.log` |
| `logs/pc-budget.log`, `pc-cuLoad.log`, `pc-cuLanes.log`, `pc-pr190count.log` | PC stress/batch evidence |
| `MANIFEST.md` | File list, sizes, SHA-256 |

## 4. Deliberately not included

- `work/pcgame/pr182lanes1/candidate.bin` — 493,837,800 bytes; too large for this package. The old 147-batch table in the report is derived from it; `logs/pc-cuLanes.log` (1.0 MB) has the baseline row.
- The 5 PPM screenshot sets (2.16R/2.14R) — visual evidence, not needed for the timing/source audit; available separately.
- The full 450 KB `outputs/开发总报告.md` — only the relevant sections are included; the full report is available from the user.
- No API keys, credentials, PSV/save data, or real-save/ISO card content.

## 5. Constraints and caveats

- 2.16R is an automatic 1,989-frame replay of the selection/snow-village scenes; it is **not** the 9-star “two monsters from hell” task. No task FPS result exists.
- 2.16R village window 1701–1899: 197 perf frames (173 light / 24 detailed), excluding screenshot frames 1800/1801. The 2.14R/2.15R reports used 199 frames including 1800/1801; same-197-frame light: 2.14R 474.738, 2.15R 481.444, 2.16R 325.826. The 2.14R/2.15R displayed draw/texture values are all-frame means; do not compare them directly with 2.16R detailed draw 227.101. 2.15R detailed draw is 380.872.
- The 2.16R `texture` timer only covers the fallback path; the IndexBatch path's texture upload/decode and CPU clipping are not separately timed. `projection` is fallback-only too.
- `Key.blend` exists but `issue()` does not visibly set blend mode in the inspected code; treat this as a state-coverage gap to audit.
- 2.16R `present` 15.215 ms is display/GPU wait/swap. The GPU vertex/raster/texture time is unknown. Do not present the 15 ms as "GPU required work".
- The 2.16R `[lanes]` timer has 6 samples (every 32 frames); it is not every frame. `lanes` sample frames are detailed frames.
- 2.16R detailed vs light: `[perf]` detailed frame 330.810 ms, light 325.826 ms; detailed GE 266.775 ms vs light 260.793 ms.

## 6. Audit instructions

Read `GROK-AUDIT-PROMPT.md`, then verify independently. Do not assume the DeepSeek report is correct; check the original logs/source. Where a claim is derived rather than measured, say so. Where a measurement is missing, say what would be needed and why it matters. Do not propose code modifications as if they were implemented.
