# Measurement index

[28 December 2026 · PTM procedure index, MCU, counters and G1 playback tests](hardware/2026-12-28/)

[Repository home](../) · [Developer guides](../docs/) · [Offline checks](../tools/)

| Dataset | What to compare | Important boundary |
|---|---|---|
| [Decoder and PICA200](mvd/) | Raster vs tiled, geometry placement, serial vs concurrent rendering, 400 vs 800 display width | Separate timing and correctness jobs. Some runs use a fixed schedule. |
| [Wi-Fi interference](wifi/) | Matched delivery rates, Core 1 reservations and network-fed decoding | LAN workloads include synthetic CPU pressure. |
| [Player evidence](../player/evidence/) | FFmpeg references, submitted frames and end-to-end playback | Stock MVD with verification enabled. Player logs stay beside the patch. |

## Reading the numbers

Hardware FPS measures decoder work. Wall FPS includes the measured pipeline. Submission rate measures frames handed to presentation. None alone establishes LCD refresh cadence or audible synchronization.

Compare runs with the same input, output dimensions and verification mode. Use the [source manifest](sources.sha256) to identify the original local inputs. It records provenance rather than hashes of the exported tables.

## Extended archive

[Codec records](codecs/) · [Hardware](hardware/) · [Additional presentation](presentation/) · [Hybrid](hybrid/) · [Memory](memory/) · [Wi-Fi](wifi/). The [archive provenance manifest](archive-provenance.json) records original and archived SHA-256, with transformations noted.
