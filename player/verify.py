"""Recheck the player logs against the archived FFmpeg reference CRCs."""
import csv
from pathlib import Path

ROOT = Path(__file__).resolve().parent / "evidence"
RUNS = [
    ("vp60-fix124", "vp60.avi", 299),
    ("vp61-fix124", "vp61.avi", 299),
    ("webp", "bbb-lossy.webp", 1),
    ("vp8-124", "bbb-vp8-320x240-24.webm", 1560),
    ("vp8-720p-fenced800", "bbb-vp8-1280x720-24.webm", 1560),
    ("final-vp8-1080p", "bbb-vp8-1920x1080-30.webm", 1950),
    ("final-h264-1080p-tiled", "bbb-h264-1920x1080-30-high.mp4", 1950),
]


def read(name):
    with (ROOT / name).open(newline="") as stream:
        return list(csv.reader(stream))


def main():
    total = 0
    for run, source, count in RUNS:
        ref = read("reference/" + source + ".crc.csv")[1:]
        records = read("runs/" + run + ".csv")
        actual = [r[1:3] for r in records if r and r[0] == "frame"]
        summaries = [r for r in records if r and r[0] == "summary"]
        if len(summaries) != 1 or summaries[0][1:4] != [str(count), "0", "0"]:
            raise ValueError(f"{run}: invalid final summary")
        if len(actual) != count or len(ref) != count:
            raise ValueError(f"{run}: expected {count}, got {len(actual)} and {len(ref)}")
        for i, (a, b) in enumerate(zip(actual, ref), 1):
            if a != b or int(a[0]) != i or len(a[1]) != 8 or int(a[1], 16) < 0:
                raise ValueError(f"{run} picture {i}: {a} versus {b}")
        print(run, count, "matched")
        total += count
    print(total, "picture CRCs matched across", len(RUNS), "runs")


if __name__ == "__main__":
    main()
