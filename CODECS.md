# Codec evidence on the tested New 3DS

The measured Hantro G1 ASIC ID was `0x67312398`. These results apply to the specific test streams. Capability bits alone cannot establish successful decoding or the physical absence of circuitry.

| Format | Evidence | Limit |
|---|---|---|
| H.264 AVC | Both Nintendo service and independent driver produced matching reference outputs. Independent decoding covered a 1,194-picture High Profile capture. | The long run used precomputed configurations. |
| H.264 MVC | Independent driver produced two exact dependent-anchor results. Both measured MVC capability fields were 1. | Sustained stereo movie playback remains unverified. |
| VP6 | Nintendo service output matched two retained test sequences. | No independent implementation verified here. |
| VP8 | Nintendo service matched eight interdependent 64 × 64 pictures. Independent keyframe test also matched. | Broader WebM playback remains open. |
| Lossy WebP | The stock test matched a 64 × 64 image. The independent test decoded the VP8 payload. | No claim for lossless WebP, alpha or animation. |
| MPEG-4 Part 2 and Sorenson Spark | Synthesis advertised support and the corresponding fuse fields read disabled. | No successful decode established. |

Evidence summaries come from the lab notes `mvd-remote-lab/RESEARCH.md`, `codec-expansion-20261226/RESULTS.md` and `service-clock-burst/RESULTS.md`. These are fixture-level findings. No priority claim is made.
