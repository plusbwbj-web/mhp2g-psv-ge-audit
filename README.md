# MHP2G PS Vita GE Graphics-Chain Audit (2.16R)

> ## Grok, start here
>
> You are the **independent auditor** for this repository. Your job is to audit the DeepSeek Harness analysis, **not to agree with it**. **Do not modify this repository and do not implement code changes.**
>
> Read, in order: `README-AUDIT.md`, `GROK-AUDIT-PROMPT.md`, `CODEX-AUDIT-HANDOFF.md`, `GE-ANALYSIS-REPORT-v4.md`, then `source/` and `logs/`.
>
> Answer the user's 7 questions and the central question: **in the 2.16R village 260.793 ms GE time, how much is genuinely unavoidable GPU/graphics work and how much is extra overhead from the chosen Cuga→PSV conversion?**
>
> Independently verify the timer scopes; the 8,519 / 565 / 147 relationships; the 2.15R vs 2.16R comparison; the old 1.93/1.91M reference values; and the 30/60 fps conclusions. Report errors, overclaims, underclaims, and missing measurements with file/line and numeric evidence. If the data cannot support an exact answer, say so and list what would need to be measured. The full instructions are in `GROK-AUDIT-PROMPT.md`.

This repository is a **read-only audit package** prepared by DeepSeek Harness for independent review by Grok cloud. The original audit handoff was written for Codex; Codex quota is unavailable until 2026-12-27.

## Start here

1. [`README-AUDIT.md`](README-AUDIT.md) — scope, file mapping, timing caveats, known gaps
2. [`GROK-AUDIT-PROMPT.md`](GROK-AUDIT-PROMPT.md) — prompt to give Grok
3. [`CODEX-AUDIT-HANDOFF.md`](CODEX-AUDIT-HANDOFF.md) — the primary audit handoff
4. [`GE-ANALYSIS-REPORT-v4.md`](GE-ANALYSIS-REPORT-v4.md) — DeepSeek fourth-version report
5. [`DEVELOPMENT-REPORT-EXCERPTS.md`](DEVELOPMENT-REPORT-EXCERPTS.md) — relevant main-report sections
6. [`MANIFEST.md`](MANIFEST.md) — file sizes and SHA-256

The same package as a ZIP is in [`dist/GE-CODE-AUDIT-PACKAGE-20261221.zip`](dist/GE-CODE-AUDIT-PACKAGE-20261221.zip).

## Central question

In the 2.16R village **260.793 ms GE** time, how much is genuinely unavoidable GPU/graphics work, and how much is extra overhead from the chosen Cuga→PSV conversion path?

## Current DeepSeek conclusions (to be independently verified)

- 2.16R light frame 325.826 ms / 3.069 fps; GE 260.793 ms is **CPU**: 167.254 ms worker wait + 5.587 ms indexed GXM issue + 87.952 ms main-thread remainder; two geometry workers add 339.407 ms CPU on separate threads.
- `present` 15.215 ms is display/GPU wait/swap; GPU actual vertex/raster/texture time is unmeasured. The 141–149 ms old 1.93/1.91M GE is the fastest known reference, not a floor.
- 8,519 = 1 clear + 8,518 content GE PRIM→DrawCall; 565.2 = 499.2 indexed + 66.0 legacy; 2.15R already had 565 submissions and IndexBatch; 2.16R added dual OrderedLanes and page matrix caching.
- 30/60 fps: 2.16R needs 9.78× / 19.55×; even GE=0 leaves 65.033 ms of GE-outside work (15.38 fps). Not reachable in this architecture.

## Contents

- `source/` — active 2.16R renderer/timers, 2.15R/2.14R comparison, Cuga GE parser, raw/skinning, strip expansion, OrderedLanes, old 1.93 batching code
- `logs/` — 2.16R/2.15R/2.14R/1.91M/1.93 logs, PC batch/load evidence
- No API keys, credentials, PSV data, real save, or ISO content are included.
- The 494 MB `candidate.bin` and PPM screenshot sets were intentionally omitted; see [`README-AUDIT.md`](README-AUDIT.md).

## Status

- DeepSeek analysis: third/fourth version, all three read-only threads returned.
- Codex independent review: pending quota (2026-12-27 06:03).
- No code was modified, no deployment, no task test; the PSV remained on app 1.93.
