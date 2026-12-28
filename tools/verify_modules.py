from pathlib import Path
import hashlib
import json
import csv
import re

root = Path(__file__).resolve().parents[1] / "data/hardware/2026-12-28/modules"


def check(ok, detail):
    if not ok:
        raise ValueError(detail)


def table(name):
    with (root / name).open(encoding="utf-8", newline="") as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def read(name):
    return json.loads((root / name).read_text(encoding="utf-8"))


files = read("checksums.json")
check(set(files) == {p.relative_to(root).as_posix() for p in root.rglob("*")
                     if p.is_file() and p.name not in ("README.md", "checksums.json")}, "module inventory")
for file, digest in files.items():
    check(hashlib.sha256((root / file).read_bytes()).hexdigest() == digest, file)
builds = read("builds.json")
for mod, count, edges in [("ptm", 742, 1536), ("pdn", 101, 97), ("mcu", 248, 495), ("mvd", 677, 1231)]:
    rows = table(mod + "/symbols.tsv")
    ids = {r["address"] for r in rows}
    check(len(ids) == len(rows) == count, mod)
    limit = 0x100000 + builds[mod]["segments"]["text"]["size"]
    for row in rows:
        addr = int(row["address"], 16)
        check(0x100000 <= addr < limit and addr % 2 == 0, row)
        check(re.fullmatch(mod + "_" + row["address"] + "_[A-Za-z0-9_]+", row["symbol"]), row)
    graph = table(mod + "/edges.tsv")
    pairs = {(r["caller"], r["callee"]) for r in graph}
    check(len(graph) == len(pairs) == edges and all(a in ids and b in ids for a, b in pairs), mod)
    if mod == "ptm":
        def records(name):
            return [json.loads(line) for line in (root / ("ptm/" + name + ".jsonl")).read_text(encoding="utf-8").splitlines()]
        main, extra = records("fields"), records("additional")
        check(len(main) == count and {r["candidate_id"] for r in main} == ids, "PTM main")
        check(len(extra) == len({r["candidate_id"] for r in extra} - ids) == 4, "PTM extra")
        check(all(len(r["fields"]) == 19 for r in main + extra), "PTM fields")
        check(pairs == {(r["candidate_id"], t) for r in main for t in r["fields"]["direct_dependencies"]["value"]}, "PTM dependencies")
dispatch = table("ptm/dispatch.tsv")
check(len(dispatch) == 104 and sum(r["evidence grade"] == "default case only" for r in dispatch) == 4, "dispatch")
check(len(read("mvd/stock-vs-public-cases.json")["cases"]) == 33, "MVD cases")
print("Verified four module maps, edges, checksums and PTM semantics.")
