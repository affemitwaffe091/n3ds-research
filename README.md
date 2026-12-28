# New Nintendo 3DS video research

[PTM, MCU, PDN and MVD maps · build hashes, dispatch tables and label importer](data/hardware/2026-12-28/modules/)

[28 December 2026 · PTM procedure index, MCU, counters and G1 playback tests](data/hardware/2026-12-28/)

Hardware decoding on the Hantro G1 (MVD), display conversion on PICA200 and the cost of Wi-Fi during playback. The repository includes a working [video player proof of concept](player/) and measurements from a physical New 3DS.

[Download the player](https://github.com/affemitwaffe091/n3ds-research/releases/tag/player-poc-124-v1159) · [Codec support](docs/codecs.md) · [Developer guides](docs/) · [Benchmark data](data/)

[GPLv3](LICENSE.md) · [Original contributions](CONTRIBUTIONS.md) · [Acknowledgments and licensing](ACKNOWLEDGMENTS.md) · [Archive coverage](docs/archive-coverage.md)

## Choose a starting point

| Goal | Start here |
|---|---|
| Play a file on a New 3DS | [Install and configure the player](player/#try-it) |
| Add VP6, VP8, WebP or 1080p AVC to a homebrew app | [Nintendo MVD service calls and buffer sizes](docs/stock-mvd.md) |
| Render tiled NV12 without a full-frame CPU copy | [PICA200 addressing and color conversion](docs/presentation.md) |
| Understand the MVC experiment | [Independent decoder and inter-view references](docs/independent.md) |
| Review the player changes | [Patch against upstream](player/extended-mvd.patch) · [Build instructions](player/BUILD-AND-USAGE.md) |
| Compare decoder, GPU and Wi-Fi costs | [Measurement index](data/) · [Player logs](player/evidence/) |

## What worked on hardware

**Nintendo’s stock service** decoded VP6.0, VP6.1, VP8, lossy WebP and 1080p H.264. The [player tests](player/TEST-RESULTS.md) matched 7,619 picture CRCs across seven runs on three revisions. VP8 reached 24 submissions/s at 720p24. Both 1080p30 verification runs finished below real time.

**The independent driver** decoded an MVC dependent anchor twice. Its [wide-screen AVC benchmark](data/mvd/) reached 26.33 FPS using a precomputed schedule. That experiment excluded audio and live networking. The player runs use a different clip and pipeline, so their rates cannot establish a driver speedup.

## Check the archive

From a checkout, run the following with Python 3.9 or newer. No extra packages, test footage or console are required.

```sh
python3 verify.py
```

This checks the archived frame records, recomputes benchmark rates and runs generated pixel-layout tests. The optional `python3 tools/verify_host.py` runs implementation tests with a C compiler. [Benchmark methodology](docs/benchmark-methodology.md) and [technical audit](docs/technical-audit.md) explain the acceptance criteria and remaining limitations. See [tools](tools/) for individual checks and capture conversion commands.

The [release](https://github.com/affemitwaffe091/n3ds-research/releases/tag/player-poc-124-v1159) contains the tested CIA, a compiled 3DSX and the complete player source in `source.tar.gz`. The repository tracks the patch and evidence. Original video, system software and private operational logs are excluded.

## Extended research archive

[Hardware](docs/hardware/) · [MVD IPC](docs/ipc/) · [Hybrid decoding](docs/hybrid-decoding/) · [Memory](docs/memory/) · [Networking](docs/networking/) · [Research implementations](research/).

[Archive coverage and limitations](docs/archive-coverage.md).

## License

Unless separately licensed, the repository owner's original contributions are available under the [GNU General Public License, version 3 only](LICENSE.md) (`GPL-3.0-only`). Commercial use is permitted. If you distribute covered binaries, provide corresponding source as required by the GPL.

Previously granted permissions, including [CC0 for earlier material](https://github.com/affemitwaffe091/n3ds-research/blob/816e6f9ceb932645131a88b37e2b30552ed5dad3/LICENSE.md), remain available. Separately licensed components retain their terms, including the [GPL-2.0-only Linux-derived code](research/independent-driver/host-core/README.md). See [licensing and provenance](ACKNOWLEDGMENTS.md#licensing-and-provenance-boundaries) before combining components.
