# PTM, power and video measurements · 28 December 2026

[PTM, MCU, PDN and MVD maps · build hashes, dispatch tables and label importer](modules/)

[Hardware index](../) · [Archive coverage](../../../docs/archive-coverage.md) · [File hashes](manifest.tsv)

## PTM v11264

The [procedure table](ptm/roles.csv) covers the original 742 candidates from phases 19–21. Read candidate IDs as hexadecimal text. The names describe observed roles. Original symbols remain unknown. The baseline grade refers to earlier review, while each field carries its own confidence. Of 260 mechanical descriptions remaining after phase 20, reviewers refined 166 and retained 94. Four later candidates are outside this population.

The [offset lifecycle](ptm/lifecycle.tsv) traces initialization, restore from CFG, persistence and invalidation. An invalid offset is consistent with the physical error. No live offset was read. The precise Friends synchronization path and any effect of online service discontinuation remain unresolved. See the [evidence classifications](ptm/findings.tsv) and the community references for [PTM](https://www.3dbrew.org/wiki/PTM_Services) and [configuration storage](https://www.3dbrew.org/wiki/Config_Savegame).

| Physical observation | Interpretation |
|---|---|
| [Phase 22](ptm/getters.json) recorded 365 successful periodic PTMU calls across 73 samples. All 73 GetSystemTime calls returned C8A0D401 despite successful initialization. | The ordinary clock continued advancing. Wrapper latency includes application overhead. |
| [Phases 22 and 24](ptm/sessions.json) include the original final session once. | These overlap the getter summary. The earlier partial export adds no independent samples. |
| [Phase 25](ptm/transitions.json) recorded 850 periodic calls over 170 samples and two charger cycles. Pedometer status changed on both closures and reopenings. | Times are relative seconds. Getters run sequentially. Continued sampling without sleep events leaves full sleep and step accuracy unverified. |

The restart after leaving the 178 MB network test is consistent with a return to 124 MB mode. No matching new crash dump was found. The reboot reason was unavailable.

## MCU and clock investigation

The ARM11 MCU module v9216 yielded 248 candidates after adding analysis entry points. The [161 branches](power/branch-inventory.tsv) across nine service families match public command coverage. This identifies dispatch cases only. See [MCU Services](https://www.3dbrew.org/wiki/MCU_Services), [PTM relationships](power/relationship-deltas.tsv) and [power evidence](power/power-domain-evidence.tsv).

Phase 27 traced shared completion state for decode and postprocessing. Four initialization paths queried identity or capabilities before their codec allocations. The expanded graph contains 677 entries and 1,231 direct edges. Indirect paths remain incomplete. Shared software state and LCD power mediation cannot establish a G1 clock source, divider, rail, frequency or independent rate control.

## Phase 16 contention

[Build 1034](counters/v1034-analysis.json) recorded 1,980 samples across 180 windows at nominal 268 MHz with L2 disabled. Median full-size postprocessing took 28.741 ms idle and 32.409 ms under memory load. [Read and write event rates](counters/v1034-counter-scope.json) fell below idle during unloaded postprocessing. Treat SCU events as contention indicators. They cannot measure total G1 traffic or calibrate its clock.

[Build 1035](counters/v1035-analysis.json) used a 116-picture GOP. The [paired analysis](counters/v1035-paired.json) excludes warmup block 0 and alternates order. Layout 0 is raster and 1 is tiled. Loads 0, 2 and 3 indicate idle, CPU memory traffic and GPU work respectively. Decode IPC excludes application checksum and presentation time. GPU submission and fencing bracket decode, with overlap duration unknown.

## Phase 29 stock G1 playback

[Picture order and reference classes](playback/source-classification.json) identify the 1,194-picture input. [Timing runs](playback/phase29-comparison.json) were separate from verification. Tiled decode alone reached 30.86 FPS. Combined single-output runs reached 18.83–18.88 FPS and multibuffer runs 24.89–24.99 FPS. None establishes sustained 30 FPS display. Linking the postprocessor does not prove that the hardware processed the same picture concurrently.

Version 1 clipped the wide image. Version 2 mapped 800 horizontal texels into 400 logical units with horizontal scale 0.5 and unchanged UVs. [Screenshot comparisons](playback/phase29-screenshot-comparison.json) and the [final-frame reference](playback/v2-screen-reference.json) cover selected images only.

**Version 3 failed presentation verification.** The [multi272 run](playback/v3-multi272-verify.json) matched all 736 reference and 458 nonreference raw CRCs, yet flagged 1,191 frames in the GPU comparison. The [independent source comparison](playback/v3-multi272-source-comparison.json) sampled 128 points per frame with a different filter. Neither check establishes LCD cadence. Version 4 had only a geometry startup record at collection time.

## Provenance

The manifest records input paths relative to the research workspace and SHA-256 before and after selection. Identical hashes indicate verbatim data. The PTM exports select descriptive fields, latency summaries, relative session statistics and transitions. The power relationship table omits private body hashes. Input filenames inside reports identify local evidence. Firmware, media, photographs, raw user activity, deployment packages and working driver trees remain outside this snapshot. No new console tests were run for this archive.
