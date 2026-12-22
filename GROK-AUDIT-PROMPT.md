# Independent Audit Prompt (for Grok Cloud)

**Grok: perform this audit now. Do not modify the repository or implement code. Read the files, verify independently, and return the audit.**

You are an independent technical auditor. The attached package contains a read-only analysis by DeepSeek Harness of the MHP2G PS Vita port (2.16R measurement build). Your job is to audit it, not to agree with it. This is the **third audit round**, the 2026-12-22 follow-up after the supplement (2026-12-21 23:3x). The latest state is in `FOLLOWUP-20261222.md` and the two new reports.

Read in this order:
1. `FOLLOWUP-20261222.md` — **latest**: gather A/B/C, SceShaccCg device failure, B blocked, 30 fps status
2. `README-AUDIT.md` — scope, mappings, caveats, known gaps
3. `GATHER-AB-REPORT.md`, `GPU-FIRST-B-PLAN.md` — the public reports
4. `CODEX-AUDIT-HANDOFF.md` — the audit handoff
5. `GE-ANALYSIS-SUPPLEMENT.md` — worker final and GXM capability/scheme comparison
6. `GE-ANALYSIS-REPORT-v4.md` — fourth report plus the fifth correction
7. `DEVELOPMENT-REPORT-EXCERPTS.md` and `ENGINEERING-REPORT.md` — context, including §319
8. `source/` and `logs/` — original evidence (including the new gather/B/SceShaccCg files)

The user's original questions:
1. Trace from the PSP GE command entry point.
2. Reconstruct the complete per-frame graphics chain.
3. Count different types of GE commands.
4. Measure vertex transform, clipping, batching, data copies, and GXM submission.
5. Find the source of the 8,519 calls per frame.
6. Map the 565 submissions to graphics states and draw batches.
7. Analyze the task partitioning and synchronization of the two geometry lanes.

Central question: **In the current GE time, how much is genuinely unavoidable graph/GPU work, and how much is extra overhead caused by the chosen low-efficiency conversion path?**

## What to verify this round

- **The timer calibration correction.** The six `[lanes]` samples (worker 196.334/143.073, wait 167.254, issue 5.587, indexed 499.2, bytes 807,851) are detail frames 1728/1760/1792/1824/1856/1888; their `[perf]` mean is ge **266.997**, draw 227.288, tex 1.781, proj 0.416. The light/full-window means are 260.793/227.101/1.777/0.422. Verify and state whether the supplement's corrected owner remainder **94.156**, main effective **99.743**, owner+worker **~439.15**, and the 6.2 ms difference are right; the prior 87.952/93.539/432.946 mixed frames. Wait/issue/worker attribution unchanged.
- **The worker operation counts.** Verify 8,445 eligible / 74 legacy draws → 66 legacy submits; 8,508 raw = 6,397 normal indexed + 2,111 sparse + 11 through; 1.86 frame 1799 F: 387,335 span / 5,588,434 B / weighted 181,056; 2,111 sparse 357,392 span vs 13,063 count (92.3% span, 32.9% count); 1.79 sub185 43,006 vertices / 44.886 ms; 2.16R ≈9×; intermediate Vertex 15.5 MB; owner raw 5.59 MB + bones 3.27 MB + indices 79 KB; output 807,851 B; 67,989 → 58,299; 1,677 boundary / 1,416 empty / 12,021 cut_refs / 2,604 cut_out; 106 pages at 79.7 calls/page; PC 455 vs device 499.2; vertex-capacity flush 0 / index-capacity ≤7. Are the 1.90 mix 6,397/2,111 labels post-gather and not 2.16R input? Is the "full-span decode likely largest" inference justified as an inference, or overstated? No stage timings exist; do not treat 387k×per-vertex as measured ms.
- **The 403>339 self-consistency check** and its implication (per-vertex cost lower than 1.79, or six-sample span differs from 1.86 frame 1799). Is it a valid sanity check, not a measurement?
- **The GXM capability claims.** Verify 16 attributes/streams/textures, 14 **user** UBOs (not 14 matrix slots), U8/U16 non-normalized vs U8N/U16N, U16 index <64000; default UBO vs user UBO; no documented per-UBO byte cap / dynamic per-vertex array indexing / pointer lifetime; `SceGxmProgram` compiled, patcher not compiler, no local `psp2cgc`, no `SceShaccCg` link, no GXP; current `vita2d` texture program 2 attributes/1 stream/1 WVP and no public setter; fragment linked; VTF API exists but no F32×4 format in the visible enum (F16×4 4 samples, F32/F32F32 8/16; actual VTF support/perf unverified); `sceGxmDrawInstanced` has no `instanceCount` and `indexWrap`/INSTANCE semantics are not in the local header; instance geometry reuse unknown at 8,519 calls/19,522 tris (~2.3 tris/call).
- **The scheme comparison and the no-recommendation stance.** A–H in the supplement: world CPU pre-bake; per-vertex transform index + uniform (default/user UBO) table; VTF table; per-batch/instancing; sorting; GPU skinning; per-vertex full F32 matrix; fixed-N WVP + shader branch. Are the data costs (+34.5 KB U8 / +69.1 KB U16 / +2.21 MB per-vertex matrix; table 64 B/entry; 0.81→3.0 MB+) correct? Do the schemes remove 106 page boundaries / 66 legacy / the 387k span? Is the GXM API gain really at most ~3–4 ms? Does the supplement improperly recommend a scheme?
- **The old vs new comparison.** Old 1.93 `bench193` BridgeLab GeState + CPU projection (State no transform; 147/64; CPU Vertex 40 B → TV 20 B); new 2.16R Cuga raw, Key transform, GPU WVP, 565; 2.15R already 565; 2.14R 408.881; old 1.93 140.638; 2.15R 417.550. Verify the "Cuga GE is the main cost, transform/565 secondary" claim and that 2.14R is the right isolator.
- **The unavoidable-vs-extra answer.** The supplement identifies the full-span decode (≈344k unreferenced vertices vs 1.79's 43k) as likely the largest extra, but has no direct stage timing. Give an honest answer with uncertainty and list the exact experiments needed (especially PC `RawStream gather` A/B, remap A/B, page size, single/dual worker/affinity, stage counters, same-frame detail).
- **Anything overstated, understated, or unsupported** in the supplement, v4 report, README, or handoff. Report errors/overclaims with file/line and numeric evidence.

## Constraints

- Audit only; do not implement code changes. You may propose what must be measured, but do not present code changes as done.
- Do not assume `present` is pure GPU time; it includes display/GPU wait and swap.
- Distinguish (a) measured, (b) derived from logs, (c) dependent on old 1.93/1.91M, (d) unknown/unmeasured.
- The 2.16R run is an automatic 1,989-frame replay (selection/snow-village), not the 9-star two-monster task.
- The old 87.952 / 93.539 / 432.946 numbers are retained in older sections and the v4 report's history; the supplement's correction supersedes them. Flag if any document still presents them without the correction.

Deliver:
1. A point-by-point audit of the original 7 questions, plus the new worker/GXM/pilot error items above.
2. A corrected decomposition of the GE/worker time if any number/scope is wrong.
3. A clear answer to the central question with uncertainty ranges, or an explicit statement that the data cannot support an exact answer.
4. A list of errors, overclaims, underclaims, and missing measurements.
5. A list of facts that are actually supportable and what is not (8,519/565/147, worker counts, GXM limits, scheme costs).
