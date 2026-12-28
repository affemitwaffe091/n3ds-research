"""Offline integrity and structural checks for the curated research archive."""
import csv
import hashlib
import json
from pathlib import Path
import re
from urllib.parse import unquote, urlsplit

ROOT = Path(__file__).resolve().parents[1]
def require(ok, message):
    if not ok:
        raise ValueError(message)

def read_json(path):
    return json.loads(path.read_text(encoding="utf-8"))

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

manifest = read_json(ROOT / "data/archive-provenance.json")
seen = set()
for item in manifest:
    name = item["archived"]
    path = (ROOT / name).resolve()
    require(ROOT in path.parents and path.is_file(), f"Missing or unsafe archive path: {name}")
    require(name not in seen, f"Duplicate manifest path: {name}")
    seen.add(name)
    for key in ("original_sha256", "archived_sha256"):
        require(re.fullmatch(r"[a-f0-9]{64}", item[key]), f"Invalid digest: {name}")
    require(digest(path) == item["archived_sha256"], f"Checksum mismatch: {name}")
    require(item["transformation"] != "none" or item["original_sha256"] == item["archived_sha256"], f"Unrecorded transformation: {name}")

fixtures = {
    "v019-idr64.264": (2450, "53b6427790ffb0c9603a51d93a6bcd49ee4d87b060810981bfac163dc808aea6"),
    "v019-idr64.nv12": (6144, "f62d1f59d5c880d9b2959f2930832ef3df9c46f088f848b0c10a7f84f6aac5d5"),
}
for name, (size, checksum) in fixtures.items():
    path = ROOT/"research/independent-driver/host-core/fixtures"/name
    require(path.stat().st_size == size and digest(path)==checksum, f"Fixture integrity: {name}")
vp7 = read_json(ROOT/"data/codecs/vp7-init.json")
require(vp7["result"]=="0xD9617384" and vp7["frames"]==0 and vp7["submitted"] is False
        and vp7["trace"][-1]=="VP7 init result d9617384", "VP7 trace")
json_count = csv_count = row_count = 0
for path in sorted((ROOT / "data").rglob("*")):
    if path.suffix == ".json":
        read_json(path)
        json_count += 1
    elif path.suffix == ".csv":
        with path.open(newline="", encoding="utf-8-sig") as file:
            rows = csv.reader(file)
            header = next(rows)
            require(bool(header) and len(set(header)) == len(header), f"Invalid header: {path}")
            for number, row in enumerate(rows, 2):
                require(len(row) == len(header), f"Column count at {path}:{number}")
                row_count += 1
        csv_count += 1

for codec in ("h263", "sorenson", "mpeg4"):
    result = read_json(ROOT / f"data/codecs/legacy/{codec}-physical-error.json")
    require(result["submitted"] is True and result["status"] == "0x10100" and result["polls"] == 1 and result["output_changed_bytes"] == 0, f"Legacy evidence mismatch: {codec}")
hevc = read_json(ROOT / "data/codecs/expansion/hevc-admission.json")
require(hevc["admission"] == "G1_NOT_G2" and hevc["submitted"] == "0", "HEVC admission mismatch")
mvc = read_json(ROOT / "data/codecs/mvc/dependent-comparison.json")
require(mvc["bytes"] == 460800 and mvc["mismatch_bytes"] == 0 and mvc["full_reference_unchanged"], "MVC comparison mismatch")
trace = read_json(ROOT / "data/hybrid/r157-trace-guards/trace.json")
require(len(trace["rows"]) == 6455 and len(trace["hold_context"]) == 62, "r157 trace counts mismatch")
require(all(isinstance(row["serial"], int) for row in trace["rows"]), "r157 picture ordinal missing")

links = 0
for path in sorted(ROOT.rglob("*.md")):
    if ".git" in path.parts:
        continue
    body = re.sub(r"```.*?```", "", path.read_text(encoding="utf-8"), flags=re.S)
    for match in re.finditer(r"\[[^\]\n]+\]\(([^)\s]+)\)", body):
        target = urlsplit(match.group(1))
        if target.scheme or target.netloc:
            continue
        dest = (path.parent / unquote(target.path)).resolve() if target.path else path
        require(dest == ROOT or ROOT in dest.parents, f"Link escapes archive: {path}")
        require(dest.exists(), f"Broken relative link: {path.relative_to(ROOT)} -> {match.group(1)}")
        if target.fragment:
            if dest.is_dir():
                dest = dest / "README.md"
            if dest.suffix == ".md":
                headings = re.findall(r"^#{1,6}\s+(.+)$", dest.read_text(encoding="utf-8"), re.M)
                anchors = {re.sub(r"[^\w\- ]", "", h.lower()).replace(" ", "-") for h in headings}
                require(unquote(target.fragment) in anchors, f"Missing heading anchor: {match.group(1)}")
        links += 1
print(f"Verified {len(seen)} imported files, {json_count} JSON documents, {csv_count} CSV tables ({row_count} rows), {links} relative Markdown links.")
print("Synthetic fixture integrity, VP7, legacy codec, HEVC admission, MVC and r157 trace assertions passed.")

snapshot = ROOT / "data/hardware/2026-12-28"
with (snapshot / "manifest.tsv").open(encoding="utf-8") as stream:
    entries = list(csv.DictReader(stream, delimiter="\t"))
files = {p.relative_to(snapshot).as_posix() for p in snapshot.glob("*/*") if p.is_file() and p.parent.name != "modules"}
require(len(entries) == len(files) == 21 and files == {r["file"] for r in entries}, "December snapshot inventory")
for row in entries:
    path = snapshot / row["file"]
    require(hashlib.sha256(path.read_bytes()).hexdigest() == row["file_sha256"], str(path))
    if path.suffix in (".csv", ".tsv"):
        with path.open(encoding="utf-8") as stream:
            table = list(csv.reader(stream, delimiter="\t" if path.suffix == ".tsv" else ","))
        require(all(len(r) == len(table[0]) for r in table), str(path))
        if path.name == "roles.csv":
            require(len({r[0] for r in table[1:]}) == len(table)-1 == 742, "PTM roles")
run = read_json(snapshot / "playback/v3-multi272-verify.json")[0]
require(run["raw_checked"] == 1194 and not run["reported_pass"], "G1 verification status")
print("Verified 21 December snapshot files and PTM candidate coverage.")
