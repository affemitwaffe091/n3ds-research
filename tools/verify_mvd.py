"""Check consistency of the archived measurements with Python 3.9+."""
import csv
import math
from collections import Counter
from pathlib import Path
from statistics import mean

ROOT = Path(__file__).resolve().parent
HZ = 268111856


def read(name):
    with (ROOT.parent / "data" / "mvd" / (name + ".csv")).open(newline="") as stream:
        return list(csv.DictReader(stream))


def require(ok, message):
    if not ok:
        raise ValueError(message)


def main():
    timings = read("r131-timing")
    checks = read("r131-verification")
    require(len(timings) == len(checks) == 1194, "incomplete run")
    require(sorted(int(x["decode"]) for x in timings) == list(range(1194)), "decode order")
    require(Counter(x["type"] for x in timings) == {"I": 12, "P": 594, "B": 588}, "picture mix")
    for rank, (t, c) in enumerate(zip(timings, checks)):
        require(int(t["display"]) == rank, "display order")
        require(all(t[k] == c[k] for k in ("display", "decode", "type")), "frame identity")
        require(len(c["crc32"]) == 8 and int(c["crc32"], 16) >= 0, "CRC format")
        require(0 <= int(c["max_rgb"]) <= 7, "RGB error")
    runs = {r["run"]: r for r in read("wide")}
    run = runs["r131strip-800-2-1"]
    for field, column in [("mvd", "mvd_observed_ms"), ("gpu", "gpu_ms"),
                          ("prep", "prep_ms"), ("cache", "cache_guard_ms")]:
        ms = mean(int(t[field + "_ticks"]) for t in timings) * 1000 / HZ
        require(math.isclose(ms, float(run[column]), abs_tol=0.00001), column)
        print(f"{field} mean {ms:.4f} ms")
    for name, row in runs.items():
        fps = int(row["pictures"]) / float(row["wall_s"])
        require(math.isclose(fps, float(row["wall_fps"]), rel_tol=0.00001), name)
    print(f"Checked {len(runs)} run rates and {len(checks)} paired frame records")


if __name__ == "__main__":
    main()
