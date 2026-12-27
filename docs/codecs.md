# Codec evidence on the tested New 3DS

[Guides](./) · [Repository home](../)

The measured Hantro G1 ASIC ID was `0x67312398`. These results apply to the specific test streams. Capability bits alone cannot establish successful decoding or the physical absence of circuitry.

See the [stock player proof of concept](../player/) for per-revision tests and [frame logs](../player/evidence/).

| Format | Evidence | Limit |
|---|---|---|
| H.264 AVC | Both Nintendo service and independent driver produced matching reference outputs. Independent decoding covered a 1,194-picture High Profile capture. | The independent run used precomputed configurations. Separately, the stock player matched 1,950 tiled 1080p pictures. |
| H.264 MVC | Independent driver produced two exact dependent-anchor results. Both measured MVC capability fields were 1. | Sustained stereo movie playback remains unverified. |
| VP6 | Nintendo service output matched two retained test sequences and both 299-frame player runs. | No independent implementation verified here. |
| VP8 | Nintendo service matched eight interdependent 64 × 64 pictures. Independent keyframe test also matched. | The stock player also completed WebM runs at 320 × 240, 720p and 1080p. The 1080p verification run was below real time. |
| Lossy WebP | The stock test matched a 64 × 64 image and the player verified a 640 × 360 still. The independent test decoded the VP8 payload. | No claim for lossless WebP, alpha or animation. |
| MPEG-4 Part 2 | Later Simple Profile test returned 0x00010100 and unchanged output. | Cause unresolved. |
| Sorenson Spark and H.263 | No verified physical decode in this archive. | Host preparation alone cannot establish support. |
| VP7 | Nintendo service rejected initialization. | No picture submitted. |

Evidence summaries come from the lab notes `mvd-remote-lab/RESEARCH.md`, `codec-expansion-20261226/RESULTS.md` and `service-clock-burst/RESULTS.md`. These are fixture-level findings. No priority claim is made.

## Implementation notes

See [stock AVC, VP6, VP8 and WebP](stock-mvd.md), [independent MVC and other codec trials](independent.md) and [tiled output](presentation.md). [Additional source hashes](inputs.sha256) identify the implementations and reports reviewed for these guides. The later legacy-codec-probe result supersedes the earlier MPEG-4 entry that recorded no submission.
