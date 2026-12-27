# New Nintendo 3DS research

Physical measurements of Hantro G1 video decoding, PICA200 presentation and Wi-Fi contention. Snapshot from 27 December 2026.

The experiments distinguish decoder operation time, end-to-end rendering throughput and actual playback cadence. A completed GPU job alone cannot establish what appeared at every LCD refresh.

This archive contains curated measurements and analysis. Original video, decoded frames, screenshots, system software, third-party SDK sources and device-specific operational logs stay outside this archive. Player binaries are separate release assets.

## [Try the stock MVD player](player/)

[Download the player](https://github.com/affemitwaffe091/n3ds-research/releases/tag/player-poc-124-v1159) or [inspect the seven physical runs](player/TEST-RESULTS.md). The player demonstrated VP6, VP8, lossy WebP and native tiled 1080p AVC through Nintendo’s service. All 7,619 picture CRCs matched across the tested revisions. VP8 reached 24 submissions/s at 720p24. Both 1080p30 verification runs finished below real time. Run `python3 player/verify.py` to check the logs.

## Independent decoder benchmarks

| Test on a New 3DS | Measurement | Scope |
|---|---:|---|
| r129 direct presentation, 400 × 224 | 26.25 FPS | Mean of two timing runs |
| r129 direct presentation, 800 × 224 | 26.18 FPS | Same capture, interleaved with 400-wide runs |
| r131 shared geometry, 800 × 224 | 26.33 FPS | 1,194 frames in 45.35 seconds |
| r131 validation, 800 × 224 | 1,194 / 1,194 | Every decoded picture matched the reference CRC. Maximum RGB channel error was 7/255 |
| Earlier two-bank decoder, 400 × 224 | 27.39 FPS | Final CRC only, different renderer |

The r129 width comparison cost about 0.07 FPS on this clip. The decoder and renderer run concurrently, so doubling the number of displayed samples does not double wall time. **Sustained 1080p30 at 800 × 240 remains open.** The stock and custom pipelines still need a matched end-to-end wide-mode comparison.

## Reproduce the experiments

- [Nintendo service guide](docs/stock-mvd.md) gives the working AVC 1080p, VP6, VP8 and lossy WebP settings, packet handling and example FFmpeg commands.
- [Independent driver and MVC](docs/independent.md) explains how the lab constructed the base reference, verified a dependent anchor and managed the six-slot 1080p arena.
- [Tiled NV12 and PICA200](docs/presentation.md) covers byte addressing, texture views, strip reuse, color conversion and verification.

Run `python3 tools/test_layout.py` for generated host tests. The [layout helper](tools/mvd_layout.py) packs small VP8/WebP fixtures, flips VP6 planes and detiles a padded AVC frame. These utilities run without a console. The hardware recipes describe the original experiments and require a separate 3DS client.

## Explore the measurements

- [Experiment guide](METHODS.md) covers the test clip, interpretation and limitations.
- [Codec evidence](CODECS.md) separates stock service tests, independent decoding and advertised capabilities.
- [Wide-mode runs](data/wide.csv) include controls and unsuccessful optimization comparisons.
- [Per-picture timing](data/r131-timing.csv) and [verification](data/r131-verification.csv) use the same picture identities across two runs.
- [Wi-Fi experiments](wifi/README.md) cover network interference and compressed input starvation.
- [Source checksums](sources.sha256) identify the local inputs to the data export. The source paths are provenance labels, not files required to use this archive.

Run `python3 verify.py` from the repository root with Python 3.9 or newer. It checks the exported records and recalculates timing summaries without needing a console or media files.
