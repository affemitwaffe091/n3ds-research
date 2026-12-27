# Extended MVD Video Player · New 3DS proof of concept

[Repository home](../) · [Evidence index](evidence/) · [Developer guides](../docs/)

[Download the tested CIA, 3DSX and player source](https://github.com/affemitwaffe091/n3ds-research/releases/tag/player-poc-124-v1159) · [Build guide](BUILD-AND-USAGE.md) · [Physical results](TEST-RESULTS.md) · [Frame logs](evidence/)

This fork of [Core-2-Extreme's player](https://github.com/Core-2-Extreme/Video_player_for_3DS/tree/ebf2b9ad08b8a6a6b26945ae84f1ef8dc6a54197) uses Nintendo’s stock MVD service. All video reconstruction in the tested hardware modes runs on MVD. The Ani3DS contribution is a display-sized YUV extractor followed by hardware RGB565 conversion. No replacement MVD module or hybrid frame reconstruction is involved.

## Try it

1. Download `extended-mvd-poc-124.cia` for the tested New 3DS build. The separate experimental title ID is `000400000F5CA100`. The 3DSX is compiled only. Use [SHA256SUMS](SHA256SUMS) to verify downloads. The release asset named `source.tar.gz` contains the player. GitHub's automatic source downloads contain this research repository.
2. With the app closed, create `/MVD-Test/` for your media and `/3ds/Video_player_mvd/` for settings on the SD card. Copy [qual_color_mode.txt](settings/qual_color_mode.txt) into the settings folder. Its value **ani** enables the tested compact presentation path. Without it, the default is CPU conversion.
3. Choose RGB565 and 800px mode before opening the file. Under Settings 1 → HW decoder use **MVD only** for VP6, VP8 or simple lossy WebP and **MVD tiled** for the 1080p H.264 example. Disable lower-resolution reconstruction and frame skipping. See [settings](settings/README.txt) for optional presets. Avoid the experimental Y2R selector, which stalled in testing.

## What was measured

| Input | Matched picture CRCs | Observation |
|---|---:|---|
| VP6.0 and VP6.1 AVI, 320 × 240 | 299 + 299 | Both short clips played, no audio tracks |
| Lossy WebP, 640 × 360 | 1 | Still image retained and Stop worked |
| VP8 WebM, 320 × 240 | 1,560 | Completed |
| VP8 WebM, 720p24 | 1,560 | 24.00 submissions/s |
| VP8 WebM, 1080p30 | 1,950 | 13.79 submissions/s |
| AVC High Profile, 1080p30 tiled | 1,950 | 9.88 submissions/s |

These are separate physical runs across three revisions. VP6, WebP and low-resolution VP8 were verified on earlier builds. The final CIA uses 124 MiB mode with CRC checks enabled. Both 65-second 1080p clips completed with zero reported drops and ran slower than real time. Frame submission rates measure the player pipeline, including verification overhead. They do not measure display scanout, sound quality or isolated decoder throughput.

Run `python3 player/verify.py` from the repository root to compare all seven saved logs to their reference CRCs. The check covers frame order and visible reconstructed NV12 data. No footage is included. [Final telemetry](evidence/final-results.json) includes the general AVC counter discrepancy discussed in [the results](TEST-RESULTS.md).

## Rebuild or review

The tested code is ed75e38. Revision 9ac8f5d adds documentation only. Extract the player source asset and enter the player directory, or apply [extended-mvd.patch](extended-mvd.patch) to the pinned upstream checkout.

```sh
git clone https://github.com/Core-2-Extreme/Video_player_for_3DS.git player-src
git -C player-src checkout --detach ebf2b9ad08b8a6a6b26945ae84f1ef8dc6a54197
git -C player-src apply --index "$(pwd)/player/extended-mvd.patch"
git -C player-src write-tree
```

Expected tree is `b071d54ef851986ca75064635706998ffc905c59`. Follow [build instructions](BUILD-AND-USAGE.md). The source archive includes upstream dependencies and the upstream updater package. Use the explicitly named release CIA for the proof of concept. See [license](LICENSE), [toolchain and dependency hashes](build-info/build-provenance.txt) and [clean build comparison](build-info/clean-build-result.txt).

[Upstream acknowledgments and licensing](../ACKNOWLEDGMENTS.md) · [Project contributions](../CONTRIBUTIONS.md) · [Controlled memory-mode lifecycle experiment](../docs/memory/lifecycle.md).

The reported final submission FPS uses the number of intervals (N−1) divided by first-to-last submission elapsed time. Full elapsed wall time includes startup/drain; neither quantity measures panel scanout. [Benchmark methodology](../docs/benchmark-methodology.md).
