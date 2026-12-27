# Player evidence

[Player setup](../) · [Test conditions and limitations](../TEST-RESULTS.md) · [1080p telemetry summary](final-results.json)

The hardware log and FFmpeg reference in each row describe the same input. Run `python3 player/verify.py` from the repository root to compare the frame numbers and CRCs.

| Input | Pictures | Player log | FFmpeg CRCs | Extra measurements |
|---|---:|---|---|---|
| VP6.0 | 299 | [Run](runs/vp60-fix124.csv) | [Reference](reference/vp60.avi.crc.csv) | — |
| VP6.1 | 299 | [Run](runs/vp61-fix124.csv) | [Reference](reference/vp61.avi.crc.csv) | — |
| Lossy WebP | 1 | [Run](runs/webp.csv) | [Reference](reference/bbb-lossy.webp.crc.csv) | — |
| VP8 240p24 | 1,560 | [Run](runs/vp8-124.csv) | [Reference](reference/bbb-vp8-320x240-24.webm.crc.csv) | — |
| VP8 720p24 | 1,560 | [Run](runs/vp8-720p-fenced800.csv) | [Reference](reference/bbb-vp8-1280x720-24.webm.crc.csv) | [color](telemetry/vp8-720p-fenced800-color.csv) · [qualification](telemetry/vp8-720p-fenced800-qualification.csv) |
| VP8 1080p30 | 1,950 | [Run](runs/final-vp8-1080p.csv) | [Reference](reference/bbb-vp8-1920x1080-30.webm.crc.csv) | [color](telemetry/final-vp8-1080p-color.csv) · [lifecycle](telemetry/final-vp8-1080p-lifecycle.csv) · [qualification](telemetry/final-vp8-1080p-qualification.csv) |
| AVC 1080p30 tiled | 1,950 | [Run](runs/final-h264-1080p-tiled.csv) | [Reference](reference/bbb-h264-1920x1080-30-high.mp4.crc.csv) | [color](telemetry/final-h264-1080p-tiled-color.csv) · [lifecycle](telemetry/final-h264-1080p-tiled-lifecycle.csv) · [qualification](telemetry/final-h264-1080p-tiled-qualification.csv) |

The CRCs cover visible reconstructed NV12. Color records sample the converted picture. Qualification logs contain session counters and timings. Lifecycle logs cover startup and shutdown. Earlier tests lack some telemetry.

[Independent audit re-decode and fixture metadata](redecode-audit.json): all seven original reference CSVs reproduced byte-for-byte. Source media are not included.
