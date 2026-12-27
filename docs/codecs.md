# Codec evidence on the tested New 3DS

[Guides](./) · [Repository home](../)

The measured Hantro G1 ASIC ID was `0x67312398`. These results apply to the specific test streams. Capability bits alone cannot establish successful decoding or the physical absence of circuitry.

See the [stock player proof of concept](../player/) for per-revision tests and [frame logs](../player/evidence/).

| Format | Evidence | Limit |
|---|---|---|
| H.264 AVC | Both Nintendo service and independent driver produced matching reference outputs. Independent decoding covered a 1,194-picture High Profile capture. | The independent run used precomputed configurations. Separately, the stock player matched 1,950 tiled 1080p pictures. |
| H.264 MVC | Independent driver decoded the same first dependent anchor twice in separate submissions during one module lifetime. Both measured MVC capability fields were 1. | Sustained stereo movie playback remains unverified. |
| VP6.0 | Nintendo service matched retained profile-0 sequence and 299-frame player run. | No independent implementation verified. |
| VP6.1 | Nintendo service matched retained profile-3 sequence and 299-frame player run. | No independent implementation verified. |
| VP8 | Nintendo service matched eight interdependent 64 × 64 pictures. Independent keyframe test also matched. | The stock player also completed WebM runs at 320 × 240, 720p and 1080p. The 1080p verification run was below real time. |
| Lossy WebP | The stock test matched a 64 × 64 image and the player verified a 640 × 360 still. The independent test decoded the VP8 payload. | No claim for lossless WebP, alpha or animation. |
| MPEG-4 Part 2 | Later Simple Profile test returned 0x00010100 and unchanged output. | Cause unresolved. |
| H.263 | Physical 128×96 submission, status 0x00010100 on first poll; output unchanged. | No successful decode. SDK preparation matches; no enabled-G1 physical comparator. |
| Sorenson Spark | Physical 64×64 submission, status 0x00010100 on first poll; output unchanged. | No successful decode. SDK preparation matches; no enabled-G1 physical comparator. |
| VP7 | Stock initialization returned 0xD9617384 ([physical trace](../data/codecs/vp7-init.json)). | Zero pictures submitted; synthesis and fuse not advertised; independent reconstruction unverified. |
| MPEG-2 | Not advertised in measured synthesis/fuse interpretation. | No verified physical submission. |
| JPEG / MJPEG | Parent capability not advertised. | No verified physical submission; extension bit is not parent codec support. |
| VC-1 / WMV9 | Not advertised. | No verified physical submission. |
| RealVideo | Not advertised. RV20 fixture prepared on host. | RV20 is not RV8/9-family qualification. No verified physical submission. |
| AVS | Not advertised. | No verified physical submission. |
| HEVC | Physical G1 admission record rejected G1 versus G2; zero submissions. | Not a decoder error. |

Evidence summaries come from local-only lab notes `mvd-remote-lab/RESEARCH.md`, `codec-expansion-20261226/RESULTS.md` and `service-clock-burst/RESULTS.md`. These are fixture-level findings. No priority claim is made.

## Implementation notes

See [stock AVC, VP6, VP8 and WebP](stock-mvd.md), [independent MVC and other codec trials](independent.md) and [tiled output](presentation.md). [Additional source hashes](inputs.sha256) identify the implementations and reports reviewed for these guides. The later legacy-codec-probe result supersedes the earlier MPEG-4 entry that recorded no submission.


## Later legacy and High10 evidence

MPEG-4 Part 2, H.263 and Sorenson Spark each entered a physical transaction and returned status 0x00010100 with all 20,480 reserved output bytes unchanged. The two follow-up codecs were submitted after separate resets. Normal AVC and VP8 controls later each matched 6,144 bytes. Host comparison with original G1 SDK preparation corroborated codec-specific fields; the physical MPEG-4 retest again failed. This supports a hardware restriction hypothesis but does not uniquely establish it. An enabled physical G1 comparator is missing. [Original records](../data/codecs/legacy/).

The stock service accepted a 64×64 High10 input and produced an NV12-sized 8-bit-looking output, MAE about 1.5 against 8-bit conversions (not exact). Later 720p High10 had an exact first checksum and differing second checksum. These are admission/output observations, not native 10-bit storage or general High10 correctness. Oversize 1920×1440 ended in an MVD data-abort following header admission, not a clean resolution rejection. A 64×64 24-picture test with 16 SPS reference frames matched all 24 checksums; this does not demonstrate 16-reference full-HD capacity.

[Hardware characterization](hardware/) · [IPC](ipc/).

The 0x00010100 observation is DEC_ERROR_INT | DEC_IRQ, not a diagnostic identifying a fuse. See [status and result codes](hardware/status-and-results.md). The independent WebP result used the VP8 payload; the dedicated WebP service mode was qualified on the stock path only.

VP7 and MVC returned the same stock unsupported-format Result (0xD9617384), but VP7 synthesis/fuse were both zero whereas MVC synthesis/fuse were both one. Only the tested MVC dependent anchor was independently reconstructed. The API result does not distinguish an absent advertised capability from a software restriction. See [status mapping](hardware/status-and-results.md).
