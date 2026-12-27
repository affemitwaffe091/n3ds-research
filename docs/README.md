# Developer guides

[Repository home](../) · [Player](../player/) · [Measurements](../data/)

Start with the [codec evidence table](codecs.md) to check which path was tested for your format.

| Guide | What it covers |
|---|---|
| [Nintendo MVD service](stock-mvd.md) | Session setup, work memory, packet boundaries, decoding events, output draining and FFmpeg fixtures |
| [NV12 presentation](presentation.md) | Padded surfaces, 8 × 4 tiling, texture views, strip reuse and RGB validation |
| [Independent driver](independent.md) | Decoder ownership, reference slots, MVC base and dependent pictures, and failed experiments |

For an application using the original service, follow the first guide and compare your output with the [host utilities](../tools/). The [player patch](../player/extended-mvd.patch) is the integration example. Its compact path extracts display-sized YUV and uses the MVD postprocessor. The direct PICA200 renderer belongs to the separate independent-driver experiment.

[Source fingerprints](inputs.sha256) identify the local research files behind these notes. They are separate from the [release checksums](../player/SHA256SUMS).

## Extended archive

[Hardware and fuse evidence](hardware/) · [33-command IPC inventory](ipc/) · [Hybrid decoder](hybrid-decoding/) · [Memory and contention](memory/) · [Networking](networking/) · [Source implementations](../research/) · [Archive input fingerprints](archive-inputs.sha256).

[Archive coverage and limitations](archive-coverage.md).

[Original contributions](../CONTRIBUTIONS.md) · [Acknowledgments](../ACKNOWLEDGMENTS.md) · [Independent driver progression](hardware/driver-progression.md) · [Memory-mode lifecycle](memory/lifecycle.md).

[Benchmark methodology and fixtures](benchmark-methodology.md) · [Technical audit and remaining questions](technical-audit.md).

[Peer-review corrections and verification coverage](peer-review.md) · [Technical audit inputs](technical-audit-inputs.sha256) · [Peer-review inputs](peer-review-inputs.sha256).
