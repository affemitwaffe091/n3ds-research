"""Host reference conversions for the specific MVD lab captures. Python 3.9+."""
import argparse
from pathlib import Path
from zlib import crc32


def tile(x, y, pitch=1920):
    """x counts bytes, including in the interleaved UV plane."""
    return (y // 4) * pitch * 4 + (x // 8) * 32 + (y % 4) * 8 + x % 8


def visible(surface):
    """One tiled 1920x1088 NV12 surface to visible 1920x1080 NV12."""
    if len(surface) != 1920 * 1088 * 3 // 2:
        raise ValueError("expected just the padded Y and UV planes")
    out = bytearray()
    for base, height in ((0, 1080), (1920 * 1088, 540)):
        for y in range(height):
            for x in range(0, 1920, 8):
                i = base + tile(x, y)
                out.extend(surface[i:i+8])
    return bytes(out)


def flip_vp6(data):
    size = 320 * 360
    if not data or len(data) % size:
        raise ValueError("expected whole 320x240 NV12 pictures")
    out = bytearray()
    for frame in range(0, len(data), size):
        for start, rows in ((0, 240), (240, 120)):
            for y in reversed(range(start, start + rows)):
                i = frame + y * 320
                out.extend(data[i:i+320])
    return bytes(out)


def sample(frame, x, y, width):
    """r131 CPU oracle in visible screen coordinates, before LCD rotation."""
    if width not in (400, 800) or not (0 <= x < width and 0 <= y < 224):
        raise ValueError("invalid viewport or coordinate")
    u = 2 * (((2*x + 1) * 960) // (2*width))
    v = (2*y + 1) * 1080 // 448
    c = 1920 * 1088 + tile(u, v // 2)
    return frame[tile(u+1, v)], frame[c], frame[c+1]


def packets(data):
    """Yield the unwrapped payloads for the simple VP8 and WebP fixtures."""
    if data[:4] == b"DKIF" and data[8:12] == b"VP80" and len(data) >= 32:
        pos = int.from_bytes(data[6:8], "little")
        if not 32 <= pos < len(data):
            raise ValueError("bad IVF header length")
        while pos < len(data):
            n = int.from_bytes(data[pos:pos+4], "little")
            pos += 12
            if not n or pos+n > len(data):
                raise ValueError("invalid IVF frame")
            yield data[pos:pos+n]
            pos += n
    elif data[:4] == b"RIFF" and data[8:12] == b"WEBP":
        if int.from_bytes(data[4:8], "little") + 8 != len(data):
            raise ValueError("RIFF size mismatch")
        if data[12:16] != b"VP8 ":
            raise ValueError("only simple lossy WebP supported")
        n = int.from_bytes(data[16:20], "little")
        if not n or 20+n+(n & 1) != len(data):
            raise ValueError("invalid WebP payload")
        yield data[20:20+n]
    else:
        raise ValueError("expected VP8 IVF or simple lossy WebP")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("operation", choices=["pack", "flip-vp6", "detile"])
    p.add_argument("source", type=Path)
    p.add_argument("dest", type=Path)
    args = p.parse_args()
    src = args.source.read_bytes()
    if args.operation == "pack":
        result = b"".join(len(b).to_bytes(4, "little") + b for b in packets(src))
    elif args.operation == "flip-vp6":
        result = flip_vp6(src)
    else:
        result = visible(src)
    with args.dest.open("xb") as f:
        f.write(result)
    print(f"{len(result)} bytes, CRC32 {crc32(result):08x}")
