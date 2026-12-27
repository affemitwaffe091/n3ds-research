# Host tools

[Repository home](../) · [Data index](../data/) · [Tiled NV12 guide](../docs/presentation.md)

Run from the repository root with Python 3.9+. All scripts use the standard library.

| Command | Check |
|---|---|
| `python3 verify.py` | All offline data/layout/archival/lifecycle/technical checks, stopping on failure |
| `python3 tools/verify_mvd.py` | 13 measured rates, 1,194 physical CRCs and picture identities against archived software references, timing averages |
| `python3 player/verify.py` | Picture IDs and CRCs against seven saved FFmpeg references |
| `python3 tools/verify_technical.py` | Arena arithmetic, archived reference CRC tables and regeneration hashes, timing distributions and receipt accounting |
| `python3 tools/verify_host.py` | Independent driver, hybrid and player host checks (C compiler required; optional pinned FFmpeg tree) |
| `python3 tools/test_layout.py` | Generated raster and tile data, display sampling, VP6 orientation and packet framing |

## Convert a capture

```sh
python3 tools/mvd_layout.py pack video.ivf video.pack
python3 tools/mvd_layout.py pack image.webp image.pack
python3 tools/mvd_layout.py flip-vp6 raw.nv12 upright.nv12
python3 tools/mvd_layout.py detile frame.bin visible.nv12
```

Supply your own inputs. The helper creates each destination once and prints its size and CRC32. Packing accepts VP8 IVF and simple lossy WebP. The VP6 operation reverses Y and UV rows separately on 320 × 240 frames. Detiling accepts one padded 1920 × 1088 NV12 surface and emits 1920 × 1080 visible bytes in NV12 order. See [fixture recipes](../docs/stock-mvd.md) for example media generation.

These checks inspect saved data or generated examples. Reproducing physical results requires the [player](../player/) or the corresponding lab implementation.

## Verification layers

Offline checks validate archived physical records, software-reference CRCs, file hashes, layout math, lifecycle rounding and derived calculations. Host tests run portable C and Python implementations or simulations; they do not activate the console. Use `python3 tools/verify_host.py --cc gcc` or `--cc clang`; the optional `--ffmpeg /path/to/pinned/tree` compares the original spatial-direct oracle. Use `python3 tools/redecode.py --source-root /path/to/original/research/root` for fresh NV12 decoding of the original hash-matched inputs (FFmpeg and ffprobe required; no downloads). Use `--group r131`, `--group presentation`, or `--group player` to limit the scope. The small synthetic fixture can be checked without external media using `--group fixture` (omit the source root).

The [offline CI template](ci/offline.yml) can be installed as .github/workflows/offline.yml by a repository administrator with workflow-write authorization. It is not active in this archive.
