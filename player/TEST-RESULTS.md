# Physical test results — 27 December 2026

Proof of concept, not a production player or real-time performance claim. Tests used a physical New Nintendo 3DS, Nintendo's original MVD service (runtime title 0004013000004102; no external MVD CXI override), 124 MiB application memory for the final candidate, and hardware-only video reconstruction. The independent-driver override remained disabled. Existing five unrelated IPS files were unchanged. The final binary source is ed75e386eea0a5b1ce169fe7ad7117de836cea87, title version 1159, EXT_MVD_VERIFY=1. The source release adds documentation only. Prior successful codec checkpoints are distinguished below.

| Fixture | Source revision | Exact visible NV12 CRCs | Decoder errors | Result |
|---|---|---:|---:|---|
| VP6.0 320x240 AVI | fcc1328 | 299/299 | 0 | Visible playback |
| VP6.1 320x240 AVI | fcc1328 | 299/299 | 0 | Visible playback |
| Lossy WebP 640x360 | ff06ec9 | 1/1 | 0 | Visible still, retained after MVD release, Stop works |
| VP8 320x240 at 24 fps | ff06ec9 | 1560/1560 | 0 | Completed clip |
| VP8 720p24 | ed75e38 | 1560/1560 | 0 | Completed, 24.00 submissions/s |
| VP8 1080p30 | ed75e38 | 1950/1950 | 0 | Completed, 13.79 submissions/s |
| H.264 High Profile 1080p30 native 8x4 tiled | ed75e38 | 1950/1950 | 0 | Completed, 9.88 submissions/s |

Both final 1080p clips contain 65 seconds of Big Buck Bunny footage; all 1950 reconstructed pictures were submitted, zero drops. Native tiled H.264 is explicitly identified by the trace header and checked by the adapter. Full-resolution reconstruction CRCs are independent of display sampling. The H.264 general decoded counter is 1947; the authoritative MVD reconstruction/CRC records, texture publications and presentation submissions all equal 1950, including drained delayed pictures. Compact presentation uses 800x224 RGB565 on 800x240 display mode. Every converted 1080p picture passed sampled color validation (maximum 2 RGB565 steps VP8, 1 H.264). Minimum free LINEAR memory: 44.68 MiB VP8, 46.79 MiB H.264. Total elapsed playback: 143.35 s and 200.54 s. CRC verification has overhead, especially H.264's full detile scratch and CRC; these figures are not isolated decoder limits. Real-time 30 FPS is not claimed or required for this proof of concept.

Audio: Vorbis (VP8) and AAC-LC (H.264) streams were recognized and the ordinary audio path participated in both complete playback runs (1950 A/V timing samples each). H.264 internal mean absolute timestamp delta 143 ms, max 224 ms. VP8 timing has invalid extreme outliers; do not report its A/V mean as valid. No microphone/acoustic capture was available, so audible sound and external A/V sync are not independently certified. The console operator confirmed correct LCD appearance during earlier codec/presentation tests; these final runs were observed remotely via screenshots and exact reconstruction/presentation evidence. Moving framebuffer captures can show tearing artifacts and are not an LCD pixel oracle.

The 124 MiB build is retained, no custom decoder or hybrid B-picture reconstruction. Y2R selector is unqualified and not part of the demonstrated path. No new unrelated benchmarking was performed. Earlier historical checkpoints remain separate; VP6 and WebP were not re-run on the final revision because the requested scope was only the two final 1080p tests. The 3DSX compiled successfully and was reproduced byte-for-byte; only CIA installation/playback was physically tested. Clean CIA rebuild succeeded but the package hash differed, so the exact installed/qualified CIA is retained.

Evidence files and matching FFmpeg reference CRCs accompany the candidate. Original media is not bundled. See BUILD-AND-USAGE.md for reproducible build/use instructions and limitations.

Technical audit: the AVC clip is High Profile Level 4.0, 4 SPS reference frames, 41 I / 601 P / 1,308 B pictures. Reported submission rates use (N−1) / first-to-last submission interval, not total elapsed playback or measured LCD cadence. All seven original inputs were independently re-decoded with FFmpeg 8.0.1 and matched the saved 7,619 CRCs; [fixture metadata and hashes](evidence/redecode-audit.json). No new physical run.
