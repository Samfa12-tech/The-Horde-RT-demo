# Meshy v2 migration — review notes

Reviewed 7 December 2026 (AEDT). Base: `Samfa12-tech/The-Horde-RT-demo`, `main`, original `tools/meshy-safe-api.mjs` blob `9f5d9a69761d9d688a4f166538bdb59c0848c4bb` (exact local Git hash verified). No live Meshy requests, credentials, generated assets, or credit expenditure. No changes pushed.

## Apply and verify (offline tests)

```sh
git switch -c review/meshy-v2
git apply --check /path/to/meshy-v2-horde.patch
git apply /path/to/meshy-v2-horde.patch
node --check tools/meshy-safe-api.mjs
node --test tools/test/meshy-safe-api.test.mjs
git diff --check
```

Tests use Node's built-in test runner, a fake API key and a subprocess fetch preload; unexpected, missing or duplicated HTTP requests fail the tests. No packages or network access required. The mock is not a production mode. Do not run actual creation commands as smoke tests.

## Contract and scope

Existing command names, positional arguments, compact JSON output field names, `rigged|walking` variants, environment key handling, and single-shot request model remain. The new unified `status`, `task-metadata`, and `download` can also read follow-up tasks. Remesh and rig-specific commands validate task type. Creation reads `id` from the v2 full task object. The legacy `result`-only response is rejected instead of retrying. The API now reports unset timestamps as null. Input fields not sent may be absent; the tool does not fabricate defaults or recovered prompts for old refine tasks. `textureImageResolution` also reads the new `texture_resolution`. Remesh sizing fields no longer exist on newly created remesh tasks. Consumers of these JSON values must allow absent/null values. The balance command keeps `{balance}`; task status retains `consumedCredits` and `errorCode`.

The original wrapper has no built-in approval gate, budget ledger, atomic credit ceiling or preflight balance enforcement. Its existing safeguards are explicit invocations, environment-only key, balance/status inspection, and no automatic paid retries. This patch retains those boundaries. A balance is not a guarantee of authorisation or spend limit (key-level limits can still return 402). No automatic paid follow-up, retry, or v1 fallback. A malformed create response or transport failure is ambiguous: consult task history before attempting another creation. No raw response bodies or signed URLs in errors. API and asset redirects fail closed; asset fetches have no Authorization header. This may need adjustment if a provider later requires redirects.

GLB validation checks magic, version, exact file length, chunk alignment/bounds, initial JSON chunk and asset version before writing or rigging. The existing output file/byte-count/SHA-256 receipt remains. This is structural validation, not a complete glTF validator, texture/skin checker, or visual test. Failed validation does not overwrite the target. Valid downloads still overwrite an existing destination as before.

## Request migration and approval gates

These are examples for review, NOT commands to execute in tests. Each real POST can spend credits. Check current pricing, balance and per-asset approval before every paid step. Do not rerun historical provenance tasks.

1. Legacy `create` payloads containing `mode` or `preview_task_id` are rejected before any POST. For a geometry-only candidate, use `create` with a v2 request containing e.g. `{"prompt":"approved prompt","ai_model":"meshy-7.1","should_texture":false,"target_formats":["glb"]}`. Poll with `status` and inspect the mesh locally before deciding to texture it.
2. Only after approval, call new `create-retexture REQUEST.json` with `{"input_task_id":"APPROVED_TASK_ID","texture_model":"meshy-7","texture_prompt":"approved texture prompt","enable_pbr":true,"texture_resolution":"2k","target_formats":["glb"]}`. Do not assume visual or pricing equivalence to the old refine workflow. One-call generation is supported only with explicit texture model unless `should_texture:false`. Legacy `ultra_mode` and retired geometry names are blocked, not silently converted; use supported `geometry_resolution` and a deliberately selected model. The v2 texture model `meshy-7` is still valid.
3. Legacy remesh sizing/origin/conversion parameters are rejected even if null/false; a valid GLB-only remesh request is e.g. `{"input_task_id":"APPROVED_TASK_ID","topology":"triangle","target_polycount":7000,"target_formats":["glb"]}`. After its success, use new `create-resize REQUEST.json` with e.g. `{"input_task_id":"APPROVED_REMESH_ID","origin_at":"bottom"}` if bottom origin is required. Resize is a separate 1-credit task. Remesh is 5 credits; optional `create-convert REQUEST.json` is another 1 credit, not silently added. A conversion-only legacy request should instead use `create-convert`. New follow-up results use the generic status/download commands. Explicit formats are preserved; absent remesh formats now explicitly use GLB (the wrapper only downloads GLB). If other formats were relied on implicitly, set them explicitly.
4. `create-rig MODEL.glb HEIGHT_METRES` now requests `meshyrig` and `include_fingers:false` to retain legacy bone names. v2 still changes centimetres/root scale, adds four unweighted tip bones and changes clip names to Walking/Running. Do not claim exact old rig compatibility; verify Babylon/Blender import, units, bone mappings, retargeting, foot placement and animation loops with already available offline fixtures first. Height zero is permitted by v2 to preserve size; finite nonnegative height required. Rig failures may now be asynchronous (`model_not_riggable`); inspect task status, do not resubmit automatically.

## Related repositories

Owner-scoped default-branch indexed searches used `meshy-safe-api`, `api.meshy.ai`, `MESHY_API_KEY`, `meshy-7`, `create-remesh`. Index status verified: Horde and website indexed; Last Guard 1/2, Briarhold, Reef Sweep and Chrome Coalition not indexed. Direct recursive main tree listings for those five repositories were not truncated; filename triage and targeted content inspection supplement the search, not an exhaustive content scan. Other branches, archive contents, local MCP helpers, unpublished scripts and remote deployments are not audited.

- **The Horde RT**: only indexed direct API wrapper match. Historical chest/lantern provenance confirms preview/refine plus bottom-origin remesh; preserve that geometry/approval intent. Keep existing provenance unchanged. Archived Kit animation plan contains old docs links (not an executable API dependency).
  - https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/main/assets/models/props/provenance/task-7/meshy-requests.json
  - https://github.com/Samfa12-tech/The-Horde-RT-demo/blob/main/docs/references/horde-1.7/d37f1638/docs/KIT_ANIMATION_PLAN_1_7.md
- **The Last Guard (original)**: HIGH / do not run paid generator until separately migrated. `tools/meshy-generate.mjs`, blob `24acc3c2d80360e336f5e0ad9b26baa9f0ab21c8`. Lines 11, 24–55 and 303–309: obsolete guessed bases lacking `/openapi`, retired `lowpoly`/`meshy-5` configuration. Lines 346–348: legacy MCP refine. Lines 476–545: legacy REST payload/route probing and status routes. Lines 508–529 and 609–633: multiple submission attempts can occur after ambiguous failures or even after successful submit followed by poll/download failure. Lines 93–95 and 123: arbitrary `--rest-base` override can direct bearer auth to an unexpected host. Lines 201, 205–207, 459–470: signed URL and raw error logging / generic recursive URL selection (can select non-GLB input). Existing GLB validation is weak. Separate patch should use a single pinned v2 origin and one approved POST per stage, explicit supported models, exact `output` fields, no guessing or paid retry, no arbitrary authenticated origin, bounded Retry-After-aware GET polling, validated downloads, and separate fake-MCP tests. Preserve dry-run and optimisation interface; fix unknown asset selection (currently falls back to all). This second generator is NOT modified by this Horde-specific patch.
  - https://github.com/Samfa12-tech/The-Last-Guard/blob/main/tools/meshy-generate.mjs
- **The Last Guard 2**: `docs/turret-meshy-preview-request.json` uses `meshy-7.1`; war troll ledger records old MCP preview/refine/rig/animate and a 24-joint rig. Orc manifest records historical Meshy 5/6 generations. Do not mutate ledger; migrate any replay procedure/helper, and test rig assumptions. No dedicated Meshy API script found by filename triage.
  - https://github.com/Samfa12-tech/The-Last-Guard-2/blob/main/assets/war-troll/meshy-run-ledger.json
  - https://github.com/Samfa12-tech/The-Last-Guard-2/blob/main/docs/turret-meshy-preview-request.json
- **Briarhold**: tree shows baked asset/animation and retargeting tools (`tools/bake-meshy-sprite-atlas.mjs`, `tools/prepare-meshy-combat-animation.py`, `tools/prepare-meshy-humanoid-bosses.py`, `tools/retarget-meshy-animation.py`); no confirmed direct v1 caller in filename triage. Recheck content/local helper scripts before new generation. Existing baked assets need not be regenerated.
- **Reef Sweep, Chrome Coalition**: no dedicated API generator named in tree triage; Chrome Coalition has historical weapon asset handoff/normalisation scripts. Not a full content audit; no confirmed additional direct caller.
- **samfa12-website**: indexed search returned Briarhold sprite metadata/rendering and Reef Sweep asset documentation; no direct `api.meshy.ai` or v1 caller found. Asset attribution is not a live API dependency.

## Sources

- https://docs.meshy.ai/en/api/migrate-to-v2
- https://docs.meshy.ai/en/api/migrate-to-v2/reference
- https://docs.meshy.ai/en/api/changelog (API v2 GA / deprecation dated December 2 in the changelog; December 5 rigging failure behavior update)
- https://docs.meshy.ai/en/api/v2/balance
- https://docs.meshy.ai/en/api/v2/text-to-3d
- https://docs.meshy.ai/en/api/v2/remesh
- https://docs.meshy.ai/en/api/v2/rigging
- https://docs.meshy.ai/en/api/v2/retexture
- https://docs.meshy.ai/en/api/v2/resize

No live compatibility claim: old task availability, exact returned metadata, actual rig geometry, redirects and any server-side credit or model policy changes remain untested. Review current pricing and provider schemas before real use. No live requests should be used to verify this patch without separate approval.
