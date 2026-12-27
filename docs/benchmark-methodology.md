# Benchmark fixtures, evidence and interpretation

[Guides](./) · [Data](../data/) · [Fixture metadata](../data/presentation/fixture-metadata.json)

The matching 48- and 120-picture experiments use the same normalized source within each comparison, not the same source between comparisons. The original local elementary streams were inspected with ffprobe decoded frame records and FFmpeg trace_headers. The initial SPS/PPS reports progressive 8-bit 4:2:0, High Profile, CABAC, direct 8×8 inference enabled in all three fixtures.

| Fixture | Visible / stored | Level | I / P / B | SPS maximum refs / DPB frame buffering | Observed allocation slots | Source |
|---|---|---|---|---|---|---|
| synthetic48 / reorder | 1920×1080 / 1920×1088 | 4.0 | 1 / 12 / 35 | 4 / 4 | 5 | Synthetic generated H.264, not episode footage |
| temporal120 / realtrace | same | 4.0 | 2 / 52 / 66 | 4 / 4 | 5 | Synthetic temporal-direct material, original TS 30 fps, 4 s |
| genuine1194 / r127 | same | 5.0 | 12 / 594 / 588 | 5 / 5 | 6 | Genuine video, original TS 30 fps, 39.8 s; media excluded |

SPS reference count is not actual reference use for every picture. Allocation slots include output/reordering requirements; they are not extra hardware capabilities. The normalized raw elementary-stream rate reported by ffprobe can differ from container cadence (no original timestamps); do not use it to establish target FPS. The synthetic48 source has initial VUI timing 48/(2×1) = nominal 24 Hz, not a fixed-rate cadence assertion. All three initial PPS records enable weighted P prediction and implicit weighted B prediction (weighted_bipred_idc=2); VUI max_num_reorder_frames=2. The synthetic48 source is a decode workload, not a timed playback claim. Other historical inputs and generated display patterns have separate metadata and are not matched controls. The 800-wide pattern checks spatial mapping, not video decoding or motion cadence.

## Metric definitions

| Metric | What it measures | What it does not establish |
|---|---|---|
| Inverse mean observed decoder interval (historical “hardware FPS”) | 1000 / mean observed milliseconds; the independent report includes polling/observation latency | Isolated silicon cycle rate or complete playback |
| Continuous decoder wall FPS | Number of completed pictures / elapsed decoder-loop seconds, including preparation/cache/other selected overhead | Rendered or audio-synchronized frame rate |
| Stock decode IPC mean | Mean elapsed service call interval | Pure hardware execution; calls may consume headers and service work |
| Presentation wall FPS | Completed decode/render jobs / elapsed seconds for the selected 400- or 800-wide target | Actual LCD scanout cadence |
| Player submission FPS | (N−1) / first-to-last submission interval | Full start-to-finish throughput or LCD cadence |
| Complete playback | End-to-end timeline including demux, decode, audio, scheduling, holds and I/O | Pixel-exactness unless independently checked |
| Hybrid prediction | CPU entropy/metadata + PICA200 motion prediction for eligible pictures, MVD for others | Full normative residual/deblock reconstruction |

Wall-time intervals can overlap. Sum per-lane durations only for that lane's occupancy or an explicitly serial phase, not across simultaneously executing lanes. Report percent change as (candidate/baseline−1)×100 for throughput; latency reduction as (baseline−candidate)/baseline×100. Averages of per-run FPS and aggregate pictures/time differ; label which is used. Historical source rates use their recorded timer constants (not interchangeable): independent/r131 and memory examples use 268,111,856 ticks/s; player logs use 268,123,480 ticks/s. These are conversion conventions, not measured decoder frequency. MB/s uses 10^6 bytes/s; MiB/s uses 2^20. For nearest-rank percentiles, sort n samples and select ceil(p×n)−1 (zero-based). Do not silently substitute interpolated percentiles.

## Acceptance and reproducibility

FFmpeg software decoding of the same normalized compressed pictures supplies a visible raster NV12 oracle (Y then interleaved UV, excluding bottom crop and metadata). The SDK's simulated completion generates a schedule, not reconstructed pixels. Per-frame CRC32 agreement is a compact equality check, not a cryptographic proof or an independent re-decode from archived CRC rows. The short independent raster/tile runs retain actual and expected CRC values; compare status flags and picture identities as well. The r131 paired timing and verification tables have independent run boundaries and preserve display/decode/type identity; timing arms with final-only CRC must not be called all-picture qualified. The RGB oracle is a separate approximate BT.601 integer comparison, in channel units 0–255 (RGB565 step errors are different units). Direct byte comparisons in MVC use an MVC-aware software reference (edge264) for the dependent view; ordinary AVC reference decoding alone cannot validate it.

The repository does not redistribute the original clips. Fixture metadata, hashes and source names enable a researcher with lawful copies to repeat the host oracle. [Verification tools](../tools/) recalculate the stored numerical relationships, not physical provenance. All timings are single-device small-sample observations; causal attribution and statistical significance require matched repeat experiments. [Open questions](technical-audit.md) lists the evidence still needed.

## Independent host re-decode during audit

FFmpeg 8.0.1 decoded the three original source files to visible NV12. CRC32 comparisons matched 96 historical raster/tile pictures (two 48-picture runs), 240 temporal pictures (two 120-picture verification runs), and 1,194 r131 verification pictures: 1,530 comparisons over 1,362 distinct source pictures. The 120-picture SDK input packet identifiers include SPS/PPS records; compact hardware schedule identifiers differ after the second SPS/PPS. The independent recheck therefore matches by decoded packet byte position / decode ordinal and picture type, not a naive identifier equality. Only CRC tables and source fingerprints are retained. The [re-decode metadata](../data/presentation/redecode-metadata.json) records the software version and export hashes.

The stock matched experiment contains six reported verification arms (504 pictures) and twelve timing arms (1,008 pictures); the separate postprocess RGB565 arm is not an independent RGB pixel oracle. Per-picture IPC stats exclude non-picture calls, but wall FPS includes whole-run overhead. The 48-picture independent observed completion rate rises from 20.8704 to 32.5494 FPS (+55.96%); this is not a wall-presentation comparison.

The seven original player inputs were separately re-decoded by the original host reference generator. All 7,619 CRCs matched the saved software references byte-for-byte; see [player re-decode metadata](../player/evidence/redecode-audit.json). These are additional independent reference checks, not new physical runs. The player AVC input is High Profile Level 4.0, four maximum SPS references, 41 I / 601 P / 1,308 B pictures, 30 fps container cadence.

## Peer-review verification boundaries

The [r131 ordering table](../data/presentation/r131-oracle-order.csv) combines the prior FFmpeg software CRCs with freshly recovered ffprobe packet byte positions and picture types from the hash-matched original stream. Sorting unique packet positions yields decode ordinal; frame enumeration yields display ordinal. All 1,194 physical verification records agree in both orders, picture type and CRC. The timing job shares those identities but was not a second all-picture verification. The standard offline verifier compares saved references and recomputes arithmetic; it does not decode media. The optional [reference regeneration tool](../tools/redecode.py) performs fresh FFmpeg decoding if the original hash-matched inputs are supplied. Host simulation and historical physical reconstruction remain separate evidence.

The lifecycle logger from the controlled checkpoint formats milliseconds to three decimal places by dividing ticks by 268123.480. Each saved timestamp may differ from the unrounded conversion by at most 0.0005 ms; subtracting two rounded timestamps can introduce up to 0.001 ms difference. The independent MVD analysis uses 268111856 ticks per second; the difference is about 43.35 ppm relative to that convention. The actual oscillator frequency was not independently measured. Both source conventions remain intact.
