# Independent Audit Prompt (for Grok Cloud)

**Grok: perform this audit now. Do not modify the repository or implement code. Read the files, verify independently, and return the audit.**

You are an independent technical auditor. The attached package contains a read-only analysis by DeepSeek Harness of the MHP2G PS Vita port (2.16R measurement build). Your job is to audit it, not to agree with it.

Read in this order:
1. `README-AUDIT.md` — scope, mappings, caveats, known gaps
2. `CODEX-AUDIT-HANDOFF.md` — the original audit handoff
3. `GE-ANALYSIS-REPORT-v4.md` — DeepSeek's current conclusions
4. `DEVELOPMENT-REPORT-EXCERPTS.md` and `ENGINEERING-REPORT.md` — context
5. `source/` and `logs/` — original evidence

The user's questions:
1. Trace from the PSP GE command entry point.
2. Reconstruct the complete per-frame graphics chain.
3. Count different types of GE commands.
4. Measure vertex transform, clipping, batching, data copies, and GXM submission.
5. Find the source of the 8,519 calls per frame.
6. Map the 565 submissions to graphics states and draw batches.
7. Analyze the task partitioning and synchronization of the two geometry lanes.

Central question: **In the current 260 ms GE time, how much is genuinely unavoidable graph/GPU work, and how much is extra overhead caused by the chosen low-efficiency conversion path?**

What to verify, with file/line and numeric evidence:
- The scope of every timer: `[perf] ge`, `draw`, `texture`, `projection`, `present`, `audio`; `[lanes] work_us`, `wait_us`, `issue_us`; `[split]` and HLE counts. Confirm what each includes/excludes and whether any double counting or missing time exists.
- The claim that 2.16R GE 260.793 ms is CPU, containing 167.254 ms wait + 5.587 ms indexed GXM issue + 87.952 ms main-thread remainder, with 339.407 ms worker CPU on other threads.
- The 8,519 / 19,526 / 565 / 147 relationships: 8,519 = 1 clear + 8,518 content GE PRIM→DrawCall; 3,978 `sceGeListEnQueue` over 1,989 frames; 565.2 = 499.2 indexed + 66.0 legacy; old 147; 2.15R already 565; 2.15R detailed draw 380.872 → 2.16R 227.101.
- The old 1.93/1.91M reference values (140.638/271.357 ms and 148.712/272.792 ms), whether they are comparable windows, and whether using them as "fastest known, not a floor" is justified.
- The unavoidable-vs-extra arithmetic: GE wall extra 120.155/112.081 ms (46.1%/43.0%) and CPU-time extra 292.308 ms; whether the report ever conflates them.
- The 30/60 fps conclusions and the GE=0 / GE=140.638 counterfactuals.
- The old 147 batch distribution, the new 565 constraints (106 pages, 53 eligible segments, texture misses ≤108, capacity ≤28, vertex 0, ≥~257 transform/depth/blend batches), and whether these are internally consistent.
- Anything the DeepSeek report overstates, understates, or cannot support. The known missing measurements are: exact GE opcode histogram, exact per-Key 565 distribution, GPU actual vertex/raster/texture time, worker internal sub-splits, and the 66 legacy GXM time.

Constraints:
- This is an audit; do not implement code changes. You may propose what must be measured or what evidence would settle a claim, but do not present code changes as done.
- Do not assume `present` is pure GPU time; it includes display/GPU wait and swap.
- Distinguish (a) measured, (b) derived from logs, (c) dependent on the old 1.93/1.91M reference, (d) unknown/unmeasured.
- The 2.16R run is an automatic 1,989-frame replay (selection/snow-village), not the 9-star two-monster task.

Deliver:
1. A point-by-point audit of the 7 questions.
2. A corrected decomposition of the 260.793 ms GE if any of DeepSeek's numbers/scopes are wrong.
3. A clear answer to the central question with uncertainty ranges, or an explicit statement that the data cannot support an exact answer.
4. A list of errors, overclaims, underclaims, and missing measurements.
5. A list of the 565/147 mapping facts that are actually supportable and what is not.
