# Publishing new audit files

Rule from the user (2026-12-21 23:30): **all new GE audit files must be uploaded**, so Grok can follow the latest progress.

## Scope

Add to this repository (and `MANIFEST.md`):

- every new GE analysis / report / supplement / audit prompt / handoff;
- every new relevant log (PSV `errors`, PC `cuLanes`/`cuLoad`/`cuPages`/span/bench logs);
- every new supporting source, header, build script or evidence file;
- README / README-AUDIT / GROK-AUDIT-PROMPT / CODEX-AUDIT-HANDOFF updates when conclusions change.

Do **not** add: `candidate.bin`, PPM screenshot sets, real saves, ISO/card content, API keys, credentials, the full internal `outputs/开发总报告.md`, `work/agent-context.md`, or PSV personal data. If the user explicitly asks to publish internal logs, that is a separate decision.

## Procedure

1. Copy the new/updated file into the corresponding path in this staging directory (`work/grok-audit-package/` in the project).
2. Update `README.md` / `README-AUDIT.md` if the reading order or conclusions changed.
3. Regenerate `MANIFEST.md` (sizes + SHA-256 of every package file except `MANIFEST.md` and the ZIPs).
4. Optionally rebuild the ZIP in `dist/` (exclude `.git`, `dist/`, and the large PC logs; the full-size logs remain individual files in the repo).
5. Run:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File publish-audit.ps1 -Message "Add <what>"
```

The script uses `gh` (logged-in account `plusbwbj-web`) and the GitHub **Git Data API** (blobs → tree with `base_tree` → commit → ref), so it works even when `git push` to github.com:443 is blocked. It creates one commit and prints the commit URL. It does not force-push and does not delete files.

## Current package

- Repository: https://github.com/plusbwbj-web/mhp2g-psv-ge-audit
- This update: supplement + worker/GXM evidence (1.79 `bench185`, GXM headers, new PC logs, actual build script, Vulkan reference shader), updated README/handoff/prompt/manifest, `PUBLISHING.md`/`publish-audit.ps1`.
- Not included: the full internal development report and agent context; candidate/PPM/save/ISO/API keys.

## Notes

- Keep the public repo read-only for Grok; the user/agent are the only writers.
- `git push` may be blocked by the network; the API path is the reliable one.
- If a new file is >100 MB, split or do not publish; GitHub blob limits apply.
