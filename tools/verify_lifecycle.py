"""Recompute the lifecycle comparison from archived, sanitized measurements."""
import csv
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
D = ROOT / "data/memory/lifecycle"

def load(path):
    return json.loads(path.read_text(encoding="utf-8"))

def require(ok, message):
    if not ok:
        raise ValueError(message)

configs = [load(D / f"configuration-{m}.json") for m in (124, 178)]
require(configs[0]["SystemModeExt"] == "124MB" and configs[1]["SystemModeExt"] == "178MB", "mode selection")
require({k:v for k,v in configs[0].items() if k != "SystemModeExt"} ==
        {k:v for k,v in configs[1].items() if k != "SystemModeExt"}, "other packaging fields differ")
summary = load(D / "summary.json")
require(len(summary) == 6, "six internal runs")
seen = set()
external = set()
for item in summary:
    mode, workload = item["mode_mib"], item["workload"]
    name = f"{mode}-{workload}"
    require(name not in seen, "duplicate lifecycle arm")
    seen.add(name)
    with (D / "internal" / f"{name}-exit.csv").open(newline="") as f:
        rows = list(csv.DictReader(f))
    require(all(int(a["ticks"]) <= int(b["ticks"]) for a,b in zip(rows, rows[1:])), "non-monotonic ticks")
    events = {r["event"]: float(r["ms"]) for r in rows}
    pairs = {
        "first_frame_ms": ("main.enter", "menu.first.frame"),
        "exit_ms": ("menu.exit.begin", "menu.exit.return"),
        "video_exit_ms": ("menu.exit.begin", "video.exit.done"),
        "settings_exit_ms": ("video.exit.done", "settings.exit.done"),
    }
    for key, (a,b) in pairs.items():
        require(item[key] == round(events[b] - events[a], 3), f"{name}: {key}")
    for action in ("start", "exit"):
        path = D / "external" / f"{name}-{action}.json"
        if not path.exists():
            require(action not in item, "missing external observation")
            continue
        external.add(path.name)
        rows = load(path)
        # Some original scripts reset the observer clock after the pre query.
        apps = [x for x in rows if x["kind"] == "app"]
        require(all(a["elapsed_s"] <= b["elapsed_s"] for a,b in zip(apps, apps[1:])), "non-monotonic polls")
        target, opposite = ("running", "none") if action == "start" else ("none", "running")
        first = next(x["elapsed_s"] for x in apps if x["value"] == target)
        last = max(x["elapsed_s"] for x in apps if x["value"] == opposite and x["elapsed_s"] < first)
        actual = {"last_opposite_state_s":last, "first_target_state_s":first,
                  "capture_return_s":[x["elapsed_s"] for x in rows if x["kind"] == "screen" and x["value"] == "capture_returned"],
                  "pre":next((x["value"] for x in rows if x["kind"] == "pre"),None),
                  "post":next((x["value"] for x in rows if x["kind"] in ("post","sysinfo")),None)}
        require(actual == item[action], f"{name}: {action} summary mismatch")
        if mode == 178:
            require(actual["post"]["uptime"] < actual["pre"]["uptime"], "restart observation")
            require(actual["post"]["mem_app_kb"] == (182272 if action == "start" else 0), "178 MiB memory reading")
require(seen == {f"{m}-{w}" for m in (124,178) for w in ("idle","software","hardware")}, "missing comparison arm")
require(external == {p.name for p in (D/"external").glob("*.json")} and len(external) == 10, "external log coverage")
vp8 = load(D/"vp8-178.json")
with (ROOT/"player/evidence/reference/bbb-vp8-320x240-24.webm.crc.csv").open(newline="") as f:
    ref = list(csv.DictReader(f))
require(vp8["header"] == ["mode","0","320","240","verify","1","tick_hz","268123480"], "VP8 header")
require(len(vp8["frames"]) == len(ref) == 1560, "VP8 frame count")
require([(r[1],r[2]) for r in vp8["frames"]] == [(r["picture"],r["crc32"]) for r in ref], "VP8 CRC mismatch")
require(vp8["summary"][:4] == ["summary","1560","0","0"], "VP8 run status")
print("Lifecycle: six internal comparisons, ten external logs, six 178 MiB restart observations; 1,560 additional VP8 CRCs matched.")
