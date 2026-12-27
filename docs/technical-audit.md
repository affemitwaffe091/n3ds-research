# Technical accuracy audit

[Guides](./) · [Methodology](benchmark-methodology.md) · [Source fingerprints](technical-audit-inputs.sha256)

Audit baseline 2ef5bb7cfda2338e4c8b98d0fc2e20455a9f4217. The physical console was not accessed. Historical raw records and imported source remain unchanged; new numerical projections retain original hashes. The audit reviews primary guides and associated archived/source evidence, rather than asserting exhaustive independent validation of every historical implementation or all upstream register semantics.

| Severity | Finding and disposition |
|---|---|
| Major interpretation | Stock MVC rejection was a specific software command failure, not a hardware fuse verdict. Recovered code clears the software capability; physical reports and dependent-anchor reconstruction are separate evidence. |
| Major interpretation | Same MVC anchor decoded twice, not two distinct anchor pictures. Unchanged full reference snapshot does not establish which bytes were accessed or required. |
| Major reproducibility | r131 allocation derivation and inherited synchronization/status allowance were unspecified. Source-derived alignment, packet capacity, allocation formula and reference configuration now documented and checked. |
| Major reproducibility | Fixture level and reference counts were omitted; realtrace name could be mistaken for real episode footage. FFmpeg-derived metadata and matched workload descriptions now explicit. |
| Major reproducibility | Missing headers and host test helpers prevented seven C tests and two Python suites from building/running. Six C tests and both Python suites are now restored; the FFmpeg spatial-direct test remains explicitly dependent on its pinned external source. |
| Moderate | Decoder status words were inconsistently formatted and sometimes unexplained. Named public bits and result domains are separated; negative codec outcomes retain the original uncertainty. |
| Moderate | Timing counters, hardware FPS, presentation FPS and player interval-based submissions needed explicit boundaries. Methodology now defines them, including source-specific timer scales, percentile method and overlap. |
| Moderate | Zero-reservation table documentation conflated columns from controls.csv. Corrected data dictionary. Hybrid natural EOF requires the separate owner receipt, not the text analyzer alone. |
| Minor | 20.1555 FPS rounds to 20.16, not 20.15. Terminology, upstream references, and source excerpt prerequisites clarified. |

## Reproduced results

- Fresh FFmpeg software decoding of the original three normalized H.264 fixtures matched 1,530 recorded CRCs (1,362 source pictures); the 120-picture alignment uses decode ordinal/type rather than SDK packet ID.
- Freshly regenerated all seven player reference CSVs from the original media with the original generator; 7,619 CRCs and exact CSV hashes matched. Player AVC was independently identified as High Profile Level 4.0, four SPS references.
- Recomputed 48-picture independent stage mean/median/nearest-rank p95/max and 55.96% observed throughput improvement; 984 further reference-buffer/temporal timing rows; six stock IPC distributions and wall rates from 18 arms.
- Recomputed 28 clock/burst records and their group medians, 357 memory table row conversions (tables overlap), ten network-fed wall rates and five paired strategy means, r157 hold totals and player submission interval rates.
- The independent host-core tests, 16 portable hybrid C programs, two Python suites and both player programs are covered by the new root host runner. The exact pinned FFmpeg checkout was recovered locally and the spatial-direct differential passed 300,000 macroblock cases for each of reference flags 3 and 7 (600,000 comparisons), including all tested reference/MV/type/subtype fields and direct masks. The dependency remains optional for a standalone archive checkout; no substitute oracle used.
- Root `verify.py` now runs `tools/verify_technical.py`; `python3 tools/verify_host.py` additionally runs the portable implementation checks.

## Repository checks

The audit rechecked every original/imported SHA-256 pair (311) and all four source-fingerprint manifests, including the exact FFmpeg files and the local player inputs (not redistributed). All 38 distinct normalized external Markdown URLs were tested: 37 resolved successfully, including all pinned GitHub source references via the API; devkitPro's homepage returned HTTP 403 to the automated HEAD request, so its availability was not independently confirmed. The existing libctru, Citro2D and Citro3D upstream repository links were verified. A repository-wide filename/content scan found no added binary or media; the tracked binary content consists of the 2,450-byte synthetic 64×64 H.264 host fixture and its 6,144-byte visible NV12 software reference. No credential/private-address/MAC/local-absolute-path patterns were detected by that scan. This is a targeted hygiene check, not a proof of absence of every possible sensitive item or a legal clearance.

## Remaining evidence needed

- Full-quality arbitrary-stream playback: a matched long stock/independent comparison with the same encoded pictures, actual 400/800 display mode, memory configuration, diagnostics, audio, network and start/drain boundaries. Observe independent LCD cadence/audio if claiming actual A/V playback.
- MVC: multiple distinct dependent-view pictures across reference changes and view ordering, independent per-picture MVC oracle; isolate metadata-region necessity only with a carefully controlled comparison of valid references. Existing successful anchor does not establish complete stereo playback or general recovery.
- Legacy codec failures: known-good physical comparator with the same source and verified register/codec configuration on a G1 implementation advertising the feature. Without that, error IRQ and unchanged output cannot distinguish hardware enforcement from configuration. No new console changes proposed here.
- Fault recovery: separate, authorized platform qualification of bounded recovery and allocation lifetime after ambiguous completion/owner termination. Mock state tests do not establish device quiescence.
- Hybrid: physical r158 or later full-episode matched tests, exact closure eligibility and retained visual-quality limitations; verify DSP audio and LCD independently before claiming external synchronization.
- Networking/cache: repeated counterbalanced experiments, matched delivered bytes/rate and memory traffic, source placement and CPU reservation. Existing correlations do not prove a specific contention mechanism or radio offload.
- Publication: review individual upstream licenses and complete corresponding-source obligations, confirm rights for project-authored material, and audit all release payloads/dependencies for the already-public repository. No proprietary SDK, firmware or video added.

Some historical aggregate values have no independently archived raw samples; preserve the source-reported figures and scope instead of inventing a reconstruction. The new consistency checks validate numerical relationships and evidence identity, not claims about the physical system beyond those historical observations.
