"""Check consistency of the archived measurements with Python 3.9+."""
import csv
import math
import hashlib
import json
import re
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
    p = ROOT.parent/"data/presentation"
    metadata = json.loads((p/"redecode-metadata.json").read_text())
    fixture = next(x for x in json.loads((p/"fixture-metadata.json").read_text())["fixtures"] if x["id"]=="genuine1194")
    require(metadata["r131_ordering"]["source_sha256"]==fixture["sha256"], "oracle input identity")
    for name in ("r131-oracle-order.csv","redecoded-r131-crcs.csv"):
        require(hashlib.sha256((p/name).read_bytes()).hexdigest()==metadata["reference_exports"][name], "oracle digest "+name)
    with (p/"r131-oracle-order.csv").open(newline="") as f:
        oracle=list(csv.DictReader(f))
    with (p/"redecoded-r131-crcs.csv").open(newline="") as f:
        crc_reference=list(csv.DictReader(f))
    require(len(oracle)==len(crc_reference)==len(checks), "oracle coverage")
    positions=sorted(int(r["packet_byte_position"]) for r in oracle)
    require(len(set(positions))==len(positions) and positions[0]>=0, "oracle packet positions")
    ordinal={p:i for i,p in enumerate(positions)}
    for rank, (t, c, o, ref) in enumerate(zip(timings, checks, oracle, crc_reference)):
        require(int(o["decode"])==ordinal[int(o["packet_byte_position"])], "oracle decode ordinal")
        require(all(c[k]==o[k] for k in ("display","decode","type","crc32")), f"oracle mismatch display {rank}")
        require(all(o[k]==ref[k] for k in ("display","crc32")), f"reference disagreement display {rank}")
        require(int(t["display"]) == rank, "display order")
        require(all(t[k] == c[k] for k in ("display", "decode", "type")), "frame identity")
        require(re.fullmatch(r"[0-9a-f]{8}",c["crc32"]) is not None, "CRC format")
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
    print(f"Checked {len(runs)} run rates and {len(checks)} paired frame records against archived independent software CRCs and packet ordering")


if __name__ == "__main__":
    main()
