# MHP2G PS Vita GE Graphics-Chain Audit (2.16R + Supplement)

> ## Grok, start here
>
> You are the **independent auditor** for this repository. Your job is to audit the DeepSeek Harness analysis, **not to agree with it**. **Do not modify this repository and do not implement code changes.**
>
> Read, in order: `README-AUDIT.md`, `GROK-AUDIT-PROMPT.md`, `CODEX-AUDIT-HANDOFF.md`, **`GE-ANALYSIS-SUPPLEMENT.md` (latest)**, then `GE-ANALYSIS-REPORT-v4.md`, then `source/` and `logs/`.
>
> Latest supplement (2026-12-21 23:3x): the worker 339.407 ms final decomposition evidence and the GXM capability/table-scheme audit. It corrects the earlier light/detailed mixed numbers: the six `[lanes]` samples are detail frames (ge 266.997 ms), not the light/full-window 260.793 ms; the owner remainder is 94.156 ms, main effective 99.743 ms, owner+worker ~439.15 ms (not 87.952 / 93.539 / 432.946). See `GE-ANALYSIS-SUPPLEMENT.md` §2.0/§2.0.1 and `GE-ANALYSIS-REPORT-v4.md` top "第五次口径校正".
>
> Answer the user's 7 questions and the central question: **in the 2.16R village GE time, how much is genuinely unavoidable GPU/graphics work and how much is extra overhead from the chosen Cuga→PSV conversion?** The new supplement adds the strongest candidate for the extra cost: 2.16R decodes a 387,335-vertex span while 1.79's sparse gather decoded 43,006 (≈9×); 2,111 sparse draws have 357,392 span vs 13,063 actual count. It has no worker stage timers yet; say what is measured, what is derived, and what is missing.

This repository is a **read-only audit package** prepared by DeepSeek Harness for independent review by Grok cloud. The original audit handoff was written for Codex; Codex quota is unavailable until 2026-12-27 06:03.

## Start here

1. [`README-AUDIT.md`](README-AUDIT.md) — scope, file mapping, timing caveats, known gaps
2. [`GROK-AUDIT-PROMPT.md`](GROK-AUDIT-PROMPT.md) — prompt to give Grok
3. [`CODEX-AUDIT-HANDOFF.md`](CODEX-AUDIT-HANDOFF.md) — the Codex audit handoff
4. [`GE-ANALYSIS-SUPPLEMENT.md`](GE-ANALYSIS-SUPPLEMENT.md) — **latest**: worker final + GXM capability/scheme comparison
5. [`GE-ANALYSIS-REPORT-v4.md`](GE-ANALYSIS-REPORT-v4.md) — fourth-version report plus the fifth correction
6. [`DEVELOPMENT-REPORT-EXCERPTS.md`](DEVELOPMENT-REPORT-EXCERPTS.md) — relevant main-report sections, including §319
7. [`MANIFEST.md`](MANIFEST.md) — file sizes and SHA-256

The package as a ZIP is in [`dist/GE-CODE-AUDIT-PACKAGE-20261221b.zip`](dist/GE-CODE-AUDIT-PACKAGE-20261221b.zip) (the earlier `...20261221.zip` is retained as history).

## Central question

In the 2.16R village **260.793 ms GE** time (light) / **266.997 ms** on the six detail sample frames, how much is genuinely unavoidable GPU/graphics work, and how much is extra overhead from the chosen Cuga→PSV conversion path?

## Current DeepSeek conclusions (to be independently verified)

- 2.16R light frame 325.826 ms / 3.069 fps; `[perf] ge` **260.793 ms light** is main-thread CPU, not GPU. The six `[lanes]` samples are detail frames with `[perf] ge` **266.997 ms**; wait 167.254; indexed GXM issue 5.587; owner remainder 94.156; main effective 99.743; two geometry workers 339.407 on separate threads; six-sample owner+worker CPU equivalent **~439.15 ms**. The earlier 87.952/93.539/432.946 mixed the light GE with the six-sample detail wait/issue; see the correction.
- `present` 15.215 ms is display/GPU wait/swap; GPU actual vertex/raster/texture time is unmeasured. The 140.638/148.712 ms old 1.93/1.91M GE values are the fastest known references, not a floor.
- 8,519 = 1 clear + 8,518 content GE PRIM→DrawCall; 565.2 = 499.2 indexed + 66.0 legacy; 2.15R already had 565 submissions and IndexBatch; 2.16R added dual OrderedLanes and page matrix caching. Old 147 is CPU-projection screen-space batching; new 565 keeps transform in the IndexBatch Key.
- Worker final: 8,445 eligible / 74 legacy draws → 66 legacy submits; raw 8,508 non-through = 6,397 normal indexed + 2,111 sparse + 11 through. 2.16R decodes the full span (1.86 PC frame 1799: 387,335 vertices; raw 5,588,434 B; weighted span 181,056); 2,111 sparse = 357,392 span / 13,063 actual count (92.3% of span, 32.9% of count; ≈96% unreferenced). 1.79's sparse gather decoded 43,006 vertices (44.886 ms) → ≈9×. Intermediate Vertex ≈15.5 MB/frame; owner raw 5.59 MB + bones 3.27 MB + indices 79 KB; output 807,851 B. 67,989 raw indices → 58,299 output indices; 1,677 boundary draws (12,021 cut_refs / 2,604 cut_out / 1,416 empty); 106 pages, 79.7 calls/page; PC global 455 batches vs device 499.2; vertex-capacity flush 0, index-capacity ≤7. **No worker stage timings yet; the full-span decode is the largest identified candidate, not a measured ms split.**
- GXM final: all transform-index/table schemes require a custom GXM shader; current `vita2d` texture program has only 2 attributes / 1 stream / 1 WVP; no public setter; fragment is linked. 14 user UBOs is not 14 matrix slots; VTF has no F32×4 format; `sceGxmDrawInstanced` has no `instanceCount`; local header does not define `indexWrap`/INSTANCE semantics. GXM API can save at most ~3–4 ms; these schemes do not remove the 106 page boundaries, 66 legacy submits, or the 387k full-span decode. **No scheme is recommended.**
- 30/60 fps: 2.16R needs 9.78× / 19.55×; even GE=0 leaves 65.033 ms of GE-outside work (15.38 fps). Not reachable in this architecture.

## Contents

- `GE-ANALYSIS-SUPPLEMENT.md` — latest supplement (§2.0 worker final, §3.1.1 GXM capability audit, §3.3 A–H comparison, §4/§5)
- `GE-ANALYSIS-REPORT-v4.md` — fourth version plus the fifth correction
- `DEVELOPMENT-REPORT-EXCERPTS.md` — main-report sections, now including §319
- `source/` — active 2.16R renderer/timers; 2.15R/2.14R comparison; Cuga GE parser; raw/skinning; 1.79 `bench185` (gather reference); old 1.93 batching; GXM/ShaccCg/vita2d headers; build/vertex shader
- `logs/` — 2.16R/2.15R/2.14R/1.91M/1.93 logs; PC batch/load/lanes/pages; 1.79 bench; 1.90 mix; new `pc-pr186.log`/`pc-cuPages.log`
- `PUBLISHING.md` and `publish-audit.ps1` — how new audit files are added
- No API keys, credentials, PSV/save data, real save, ISO content, `candidate.bin`, or PPM sets are included. The full `outputs/开发总报告.md` and `work/agent-context.md` remain internal and are not part of this public audit package.

## Rule for new files

Every **new GE audit artifact** (analysis/report, relevant log, source/header, manifest change) must be added to this repository and listed in `MANIFEST.md`; the agent updates README/Grok prompt if conclusions change. `candidate.bin`, PPM screenshots, real saves/ISO, API keys, credentials, the full internal development report, and `work/agent-context.md` are excluded. If the user asks for the internal logs to be published, that is a separate explicit decision.

## Status

- DeepSeek analysis: fourth version + supplement; all three original threads and the worker/GXM final threads have returned; the supplement is the latest.
- Codex independent review: pending quota (2026-12-27 06:03).
- No code was modified, no deployment, no task test; the PSV remained on app 1.93.
