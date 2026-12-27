# Host tools

[Repository home](../) · [Data index](../data/) · [Tiled NV12 guide](../docs/presentation.md)

Run from the repository root with Python 3.9+. All scripts use the standard library.

| Command | Check |
|---|---|
| `python3 verify.py` | All offline data/layout/archival/lifecycle/technical checks, stopping on failure |
| `python3 tools/verify_mvd.py` | 13 measured rates, 1,194 paired records and timing averages |
| `python3 player/verify.py` | Picture IDs and CRCs against seven saved FFmpeg references |
| `python3 tools/verify_technical.py` | Arena arithmetic, fresh reference CRC tables, timing distributions and receipt accounting |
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
