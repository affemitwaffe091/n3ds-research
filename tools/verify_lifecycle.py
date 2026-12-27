"""Recompute the lifecycle comparison from archived, sanitized measurements."""
import csv
import json
from decimal import Decimal
from math import isfinite
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
D = ROOT / "data/memory/lifecycle"

def load(path):
    return json.loads(path.read_text(encoding="utf-8"))

def require(ok, message):
    if not ok:
        raise ValueError(message)

HZ = 268123480
QUANTUM = Decimal("0.001")

def check_internal(rows, label, action):
    require(bool(rows), f"{label}: empty timing record")
    ticks = [int(r["ticks"]) for r in rows]
    ms = [Decimal(r["ms"]) for r in rows]
    require(ticks[0] >= 0 and all(a <= b for a,b in zip(ticks,ticks[1:])), f"{label}: non-monotonic ticks")
    require(all(a <= b for a,b in zip(ms,ms[1:])), f"{label}: non-monotonic milliseconds")
    for t,m in zip(ticks,ms):
        require(m.is_finite() and m.as_tuple().exponent == -3 and
                abs(m - Decimal(t)*1000/HZ) <= QUANTUM/2,
                f"{label}: tick conversion")
    ordered = ["main.enter","platform.init.done","settings.init.done","gpu.init.done","menu.init.return","menu.first.frame"]
    if action == "exit":
        ordered += ["menu.exit.begin","video.exit.done","settings.exit.done","platform.exit.done","menu.exit.return"]
    else:
        require(not any("exit" in r["event"] for r in rows), f"{label}: unexpected exit")
    names = [r["event"] for r in rows]
    require(all(names.count(n)==1 for n in ordered), f"{label}: required event missing or duplicated")
    indices = [names.index(n) for n in ordered]
    require(indices == sorted(indices) and indices[0] == 0 and indices[-1] == len(rows)-1,
            f"{label}: event order")
    return {r["event"]: Decimal(r["ms"]) for r in rows}, {r["event"]:int(r["ticks"]) for r in rows}

def interval(events, ticks, a,b, expected, label):
    rounded_difference = events[b]-events[a]
    exact = Decimal(ticks[b]-ticks[a])*1000/HZ
    require(rounded_difference == Decimal(str(expected)) and abs(exact-rounded_difference) <= QUANTUM,
            f"{label}: duration mismatch")

configs = [load(D / f"configuration-{m}.json") for m in (124, 178)]
require(configs[0]["SystemModeExt"] == "124MB" and configs[1]["SystemModeExt"] == "178MB", "mode selection")
require({k:v for k,v in configs[0].items() if k != "SystemModeExt"} ==
        {k:v for k,v in configs[1].items() if k != "SystemModeExt"}, "other packaging fields differ")
summary = load(D / "summary.json")
require(len(summary) == 6, "six internal runs")
seen = set()
external = set()
internal = set()
internal_rows = 0
for item in summary:
    mode, workload = item["mode_mib"], item["workload"]
    name = f"{mode}-{workload}"
    require(name not in seen, "duplicate lifecycle arm")
    seen.add(name)
    with (D / "internal" / f"{name}-exit.csv").open(newline="") as f:
        rows = list(csv.DictReader(f))
    events, ticks = check_internal(rows, name+"-exit", "exit")
    internal.add(name+"-exit.csv")
    internal_rows += len(rows)
    pairs = {
        "first_frame_ms": ("main.enter", "menu.first.frame"),
        "exit_ms": ("menu.exit.begin", "menu.exit.return"),
        "video_exit_ms": ("menu.exit.begin", "video.exit.done"),
        "settings_exit_ms": ("video.exit.done", "settings.exit.done"),
    }
    for key, (a,b) in pairs.items():
        interval(events,ticks,a,b,item[key],name+" "+key)
    start_path = D/"internal"/f"{name}-start.csv"
    if start_path.exists():
        with start_path.open(newline="") as f:
            start_rows = list(csv.DictReader(f))
        se,st = check_internal(start_rows,name+"-start","start")
        interval(se,st,"main.enter","menu.first.frame",item["first_frame_ms"],name+" startup")
        require(rows[:len(start_rows)] == start_rows, name+" startup prefix mismatch")
        internal.add(start_path.name)
        internal_rows += len(start_rows)
    else:
        require(mode == 124, name+" missing startup record")
    for action in ("start", "exit"):
        path = D / "external" / f"{name}-{action}.json"
        if not path.exists():
            require(action not in item, "missing external observation")
            continue
        external.add(path.name)
        rows = load(path)
        # Some original scripts reset the observer clock after the pre query.
        observations = [x["elapsed_s"] for x in rows if x["kind"] != "pre"]
        require(all(isfinite(t) and t >= 0 for t in observations)
                and all(a <= b for a,b in zip(observations,observations[1:])), "external event ordering")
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
        require(actual["last_opposite_state_s"] < actual["first_target_state_s"], "invalid observation bounds")
        require(all(t >= first for t in actual["capture_return_s"]), "capture before target observation")
        require(actual["post"]["mem_app_kb"] == (mode*1024 if action == "start" else 0), "application memory observation")
        if actual["pre"] is not None:
            require(actual["pre"]["mem_app_kb"] == (0 if action == "start" else mode*1024), "pre memory observation")
        if mode == 124 and actual["pre"] is not None:
            require(actual["post"]["uptime"] >= actual["pre"]["uptime"], "124 MiB uptime observation")
        if mode == 178:
            require(actual["post"]["uptime"] < actual["pre"]["uptime"], "restart observation")
            require(actual["post"]["mem_app_kb"] == (182272 if action == "start" else 0), "178 MiB memory reading")
require(seen == {f"{m}-{w}" for m in (124,178) for w in ("idle","software","hardware")}, "missing comparison arm")
require(external == {p.name for p in (D/"external").glob("*.json")} and len(external) == 10, "external log coverage")
require(internal == {p.name for p in (D/"internal").glob("*.csv")} and len(internal)==9, "internal log coverage")
vp8 = load(D/"vp8-178.json")
with (ROOT/"player/evidence/reference/bbb-vp8-320x240-24.webm.crc.csv").open(newline="") as f:
    ref = list(csv.DictReader(f))
require(vp8["header"] == ["mode","0","320","240","verify","1","tick_hz","268123480"], "VP8 header")
require(len(vp8["frames"]) == len(ref) == 1560, "VP8 frame count")
require([(r[1],r[2]) for r in vp8["frames"]] == [(r["picture"],r["crc32"]) for r in ref], "VP8 CRC mismatch")
require(vp8["summary"][:4] == ["summary","1560","0","0"], "VP8 run status")
print(f"Internal timing rows checked (including repeated startup prefixes): {internal_rows}")
print("Lifecycle: nine internal CSVs (six exit records and three startup prefixes), ten external logs, six 178 MiB restart observations; 1,560 archived VP8 CRCs matched.")
