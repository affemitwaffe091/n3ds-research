# Ani3DS hybrid 1080p research

[Guides](../) · [Code snapshots](../../research/hybrid-decoder/) · [Data](../../data/hybrid/)

The purpose is sustained 1080p30 playback on physical New 3DS, not average 30 FPS in a short benchmark. Core 0 owns MVD service/presentation and networking, Core 1 can plan headers subject to system reservation, Core 2 parses eligible disposable pictures and constructs geometry, PICA200 reconstructs prediction and presents, and DSP handles AAC. The exact core placement differs by revision.

MVD decodes references and incompatible pictures. The CPU-assisted path parses H.264 entropy, reference lists, POC and motion-vector metadata, builds compact geometry, and uses reference textures for PICA200 prediction. It deliberately omits residual reconstruction and does not establish full normative deblocking or pixel-exact output. Do not equate exact metadata/geometry with exact reconstructed pictures. Full-quality independent hardware decode is a distinct pipeline.

## Milestones

| Revision group | Change | Evidence boundary |
|---|---|---|
| r63–r79 | Tiled reference capture, packed/lazy motion metadata, entropy-only parsing, GPU prediction, compact rectangles | Component and limited-picture validation; not full playback |
| r83–r99 | Ordered hybrid presentation, shared pixels, lookahead and AAC DSP | Controlled fixtures, deadline holds still present |
| r100–r107b | Continuous compatible IDR sessions, warm large-AU support, planner worker, deadline prediction and coded-order seek cache | Matched local playback and seek tests; aggressive scheduling regressed |
| r115–r118c | Early capture, sparse metadata writes, native tiled sampling, Y2R overlap, VRAM priority and matched contention | Early capture improved metadata availability without establishing end-to-end hold reduction |
| r119–r122 | 48 presentation slots, 8 VRAM textures, 16 geometry jobs; first-failure attribution; reusable 28-block metadata pool; packet budget adjustment | r121 17,466 displayed in synthetic pause/seek stress, zero holds/fallback, peak metadata 21; online separately assessed |
| r127–r131f | Shared compressed packet ownership, heap/geometry failure diagnosis, offline and Wi-Fi qualification | See controlled comparison below |
| r138–r147 | Receipts, local seek, reference projection and matched private HTTPS controls | r147 compact authoritative precommit guard not qualified; retained prior rollback |
| r148 | Long-stream candidate from r146, without failed r147 | 26,620 coded AUs across 245 complete GOP rows in the later census; 21 holds, approximately 2.012 s; not uninterrupted |
| r149–r150 | Exact temporal direct metadata via selective reference closure; residual-store discard on exact entropy path | r149 matched neutral 960/960 each, CPU-assisted 352→384, median ready 21.5→29, zero holds both; r150 host 3,000-picture exact metadata/geometry comparison |
| r151–r154 | Measured service costs, exact capture-only projection, conservative raw omission and held host deadline model | Exact closure budget/coverage restrictions; no general scheduling or real-stream improvement established |
| r155–r157 | Natural EOF receipts, actual owner and dependency tracing | r157 full 38,925 pictures; 62 holds/5.629 s; 41 unsupported chains all ended at explicitly weighted P root |
| r158 | Allow weighted non-disposable P reference metadata; still reject weighted B targets/references | Host 120-picture fixture, 30 weighted P roots exact; 87 selected AUs exact in closure oracle; ARM build verified, physical qualification pending |

## Buffer and ownership

Compressed media span is not decoded-picture reserve. r120 diagnosed failed malloc(522240) despite aggregate free space; r121 preallocated 28 × 522,240-byte metadata blocks (14,622,720 bytes, about 13.95 MiB), with 24-block comparison. Blocks have explicit owner/epoch/identity and balanced acquire/release. Exhaustion is a recorded failure, not a blocking wait. r122 physical startup confirmed a 178 MiB application region, 96 MiB ordinary heap, initial free LINEAR 72,449 KiB. Packet-budget credit increased the example ahead cap from 11,822 to 19,502 KiB while preserving reserves.

r131 borrows refcounted compressed AVPacket storage only when padding and extent are valid; otherwise normalizes into one exact-sized padded owner. Separate planner/entropy descriptors retain shared references. Coded-order release is gated by consumer completion; original packet remains intact for rewind. An offline allocation error with fragmented arena is not necessarily Wi-Fi starvation or metadata exhaustion. GPU texture reuse needs both presentation retirement and prediction-pin/DPB release.

Offline and online r131 qualification are separate experimental conditions; CPU starvation identifies the late component, not necessarily causal network interference. See [network experiments](../networking/).

## Long real-stream evidence

r148's remaining holds often arose with abundant compressed data and exhausted decoded reserve; a difficult 145-picture GOP had 58 disposable, 23 eligible, 35 incompatible. r153 completed 38,925 displayed pictures (23,362 MVD, 15,563 prediction), 53 holds/4.577 s, no drops/omissions/resets, DSP 60,822 AAC frames without fallback, pool peak 21/28, sampled minimum free heap 20,138 KiB. Exact path had 42 requests and zero ready; visible discontinuities in bridge captures were not resolved as LCD versus capture artifacts. No claim of uninterrupted or visually exact playback.

r157 trace completed the same picture count with natural EOF receipt, no drops/omissions/errors/rebuffer/DSP fallback; 62 holds/5.629 s, peak 21/28, minimum heap 19,350 KiB. Instrumentation may perturb performance. Of 42 exact requests, 1 late and 41 unsupported. All unsupported chains terminated at weighted P roots. r158 addresses that observed blocker only; no physical success inferred.

## Independent integration

Original r158 checkpoint d2b4a978fd0fe9f64733ef59ca704e4c26233b6a. Live client 980246705e40cd258bdb73a11c78a2e5c4a62ea2; shared transport 7ef48edbb7c1cee98221e34881a380ff949af365. Shared-buffer client retains original CPU reconstruction, scheduling and presentation. Provider core ARM compiled and tested with simulation, but actual service binding, motion metadata and PP equivalence remain unverified. No independent-hybrid playback qualification.

[Revision mapping](revisions.md) · [Archive source fingerprints](../archive-inputs.sha256).

Our hybrid scheduling/metadata and prediction architecture builds on FFmpeg and its established H.264 entropy and motion logic, plus libctru/Citro libraries. See [acknowledgments](../../ACKNOWLEDGMENTS.md) for source distinctions and [original contributions](../../CONTRIBUTIONS.md).

## Prediction, audio and evidence details

Spatial direct derives motion/reference choices using spatial neighbors; temporal direct derives them from colocated reference metadata and picture-order relationships. The exact metadata path checks eligible syntax and reference closure against the pinned FFmpeg oracle. Neither exact metadata nor GPU prediction verifies residual reconstruction. Core1 reservation is a scheduler allocation, not an independent dedicated processor; core assignments are revision-specific. AAC DSP eligibility in the archived r98 helper is LC, one 1024-sample block, supported rate indices 3–11, mono/stereo, at most 2048 bytes ADTS; raw AAC requires the validated ASC and bounded wrapping. Other AAC forms are not established by this path. Audio counters record software/backend processing, not acoustic or LCD synchronization. The r157 text analyzer alone has natural_eof_proven=false; the separate binary owner receipt has natural_eof=1 and finalized=1, and is the basis for the stronger conclusion. [Owner receipt](../../data/hybrid/r157-trace-guards/owner.json) · [Audio helper](../../research/hybrid-decoder/r158/vp/r98_aac.h) · [Methodology](../benchmark-methodology.md).
