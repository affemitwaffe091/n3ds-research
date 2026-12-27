"""Recalculate archival arithmetic and compare historical CRCs to archived software references.

No media, console or third-party SDK is required. This checks recorded evidence,
not physical provenance or the correctness of a new hardware implementation.
"""
import csv
import hashlib
import json
import math
from collections import Counter
from pathlib import Path
from statistics import mean, median

ROOT = Path(__file__).resolve().parents[1]
P = ROOT / "data/presentation"
HZ = 268111856


def load(path):
    return json.loads((ROOT / path).read_text())


def rows(path):
    with (ROOT / path).open(newline="") as f:
        return list(csv.DictReader(f))


def require(ok, label):
    if not ok:
        raise ValueError(label)


def close(a, b, label):
    require(math.isclose(float(a), float(b), rel_tol=1e-8, abs_tol=1e-7),
            f"{label}: {a} != {b}")


def rank(values, fraction):
    return sorted(values)[math.ceil(len(values)*fraction)-1]


def stats(values, reported, label):
    derived = dict(mean=mean(values), median=median(values),
                   p95=rank(values,.95), p99=rank(values,.99),
                   maximum=max(values), max=max(values))
    for k in derived.keys() & reported.keys():
        close(derived[k], reported[k], f"{label} {k}")


def main():
    meta = load("data/presentation/fixture-metadata.json")
    a = meta["r131_arena"]
    align = lambda n: (n+4095)//4096*4096
    require(a["stored_height"] == align16(a["visible_height"]), "coded height")
    mb = a["width"]//16 * a["stored_height"]//16
    require(a["macroblocks"] == mb == 8160, "macroblocks")
    require(a["visible_nv12"] == a["width"]*a["visible_height"]*3//2, "visible NV12")
    require(a["padded_nv12"] == mb*384 and a["motion_vector_bytes"] == mb*64, "picture regions")
    require(a["frame_bytes"] == mb*(384+64)+32 and a["sync_bytes"] == 32, "frame allocation")
    require(a["stream_capacity"] == align(a["max_packet_bytes"]+a["input_padding_bytes"]), "stream capacity")
    require(a["auxiliary_offset"] == a["stream_capacity"]+4096, "aux offset")
    require(a["first_picture_offset"] == a["auxiliary_offset"]+align(a["auxiliary_bytes"])+4096, "picture offset")
    require(a["slot_stride"] == align(a["frame_bytes"])+4096, "slot stride")
    require(a["arena_bytes"] == a["first_picture_offset"]+a["slots"]*a["slot_stride"] == 22212608, "arena size")
    require((640*480//256)*(384+64)+32 == 537632, "MVC base allocation")
    require((448*mb+32)*6+8192+448*mb+4096 == 25602240, "stock work size")
    require(((0xD9617384>>27)&31,(0xD9617384>>21)&63,(0xD9617384>>10)&255,0xD9617384&1023)==(27,11,92,900), "Result fields")
    require((1<<12)|(1<<8)==0x1100 and (1<<16)|(1<<8)==0x10100, "IRQ masks")
    for f, n, level, refs in zip(meta["fixtures"],(48,120,1194),(40,40,50),(4,4,5)):
        require(sum(f["picture_counts"].values())==n and f["stream"]["level"]==level
                and f["sps_pps_initial"]["max_num_ref_frames"]==refs, f["id"])
    oracle = load("data/presentation/redecode-metadata.json")
    for name,h in oracle["reference_exports"].items():
        require(hashlib.sha256((P/name).read_bytes()).hexdigest()==h, name)
    ref48 = {int(r["picture_id"]):r["crc32"] for r in rows("data/presentation/redecoded-synthetic48-crcs.csv")}
    ref120 = {int(r["decode"]):(r["type"],int(r["crc32"],16)) for r in rows("data/presentation/redecoded-temporal120-crcs.csv")}
    ref1194 = rows("data/presentation/redecoded-r131-crcs.csv")
    require(len(ref48)==48 and set(ref120)==set(range(120)) and len(ref1194)==1194, "oracle sizes")
    physical = rows("data/mvd/r131-verification.csv")
    require([(r["display"],r["crc32"]) for r in physical]==[(r["display"],r["crc32"]) for r in ref1194], "r131 oracle")
    counts = 1194
    fps = []
    for name in ("high1080","tiled1080"):
        run = load(f"data/presentation/matched-{name}.json")
        rr = run["rows"]
        require(len(rr)==run["frame_count"]==48 and {r["picture_id"] for r in rr}==set(ref48), name)
        for r in rr:
            require(r["actual_crc32"]==r["expected_crc32"]==ref48[r["picture_id"]], name+" CRC")
            require(r["status"] in (0x1100,0x01001100), name+" status")
        for field,key in (("prep","prep"),("configuration","configuration"),("hardware","observed"),
                          ("cache","cache"),("ack","ack"),("verify","verification"),("total","total")):
            vals=[r[key+"_ticks"]*1000/HZ for r in rr]
            stats(vals,run["reported"]["stats"][field],name+" "+field)
        vals=[r["observed_ticks"]*1000/HZ for r in rr]
        rate=1000/mean(vals)
        close(rate,run["reported"]["hardware_fps"],name+" observed FPS")
        require(sum(v>1000/30 for v in vals)==run["reported"]["over_budget"], name+" deadline")
        fps.append(rate)
        counts += len(rr)
    other=0
    for folder in ("refbuf1080","realtrace"):
        for run in load(f"data/presentation/{folder}/physical.json"):
            rr=run["rows"]; name=folder+" "+run["label"]
            vals=[r[10]*1000/HZ for r in rr]
            stats(vals,dict(median=run["median_ms"],p95=run["p95_ms"],max=run["max_ms"]),name)
            if "p99_ms" in run: close(rank(vals,.99),run["p99_ms"],name+" p99")
            close(1000/mean(vals),run["hardware_fps"],name+" observed FPS")
            close(1000*len(rr)/run["elapsed_ms"],run["wall_fps"],name+" wall FPS")
            require(sum(v>1000/30 for v in vals)==run["over_budget"],name+" deadlines")
            require(sum(r[4]==r[5] for r in rr)==run["verified"],name+" CRC count")
            for typ, value in run["bytype"].items():
                close(mean(v for v,r in zip(vals,rr) if chr(r[1])==typ),value,name+" "+typ)
            if folder=="realtrace" and run["verified"]==120:
                require(all((chr(r[1]),r[4])==ref120[i] for i,r in enumerate(rr)),name+" independent oracle")
                counts += len(rr)
            other+=len(rr)
    require(counts==sum(oracle["independent_crc_comparisons"].values())==1530,"reference total")
    print(f"Archived physical CRC comparisons against software references: {counts}; other independent timing rows: {other}")
    print(f"48-picture observed completion throughput: {fps[0]:.4f} -> {fps[1]:.4f} FPS ({(fps[1]/fps[0]-1)*100:.2f}%)")
    stock=load("data/presentation/stock-matched-runs.json")
    require(len(stock)==18 and all(r["reported_pass"] and r["bad"]==0 for r in stock),"stock run reports")
    require(sum(r["frames"] for r in stock if r["verification"])==504,"stock correctness count")
    require(sum(r["frames"] for r in stock if not r["verification"])==1008,"stock timing count")
    for run in load("data/mvd/matched-stock.json"):
        group=[r for r in stock if not r["verification"] and r["fixture"]==run["fixture"] and r["mode"]==run["mode"]]
        require(len(group)==run["runs"],"stock timing count")
        close(sum(r["frames"] for r in group)*1000/sum(r["wall_ms"] for r in group),run["wall_fps"],"stock wall FPS")
        packets=[p for r in group for p in r["packets"] if p["is_picture"]]
        require(len(packets)==sum(r["frames"] for r in group),"stock picture calls")
        stats([p["decode_ipc_ms"] for p in packets],run["decode_ipc_ms"],"stock IPC")
        close(mean(p["prep_ms"] for p in packets),run["prep_mean_ms"],"stock prep")
    print("Stock: 18 arms, 504 verification / 1008 timed pictures; six aggregate rates and IPC distributions")
    total=0
    for folder, filename, mode in (("axi-burst","results-804.json",None),("clock-gating","physical-results.json","804"),("clock-gating","physical-results-268.json","268")):
        rr=load(f"data/hardware/{folder}/{filename}")["rows"]
        groups=load(f"data/hardware/{folder}/comparison.json")["median_ms"]
        if mode: groups=groups[mode]
        key="clock_gate" if mode else "burst"
        for r in rr:
            close(r["done_ticks"]*1000/HZ,r["ms"],folder+" timer")
            require(r["status"]==0x1100 and r["mismatches"]==0,folder+" status/CRC")
        for fixture, settings in groups.items():
            for setting, val in settings.items():
                close(median(r["ms"] for r in rr if str(r["fixture"])==fixture and str(r[key])==setting),val,folder+" median")
        total+=len(rr)
    print(f"Clock-gating and burst: {total} timing records")
    n=0
    for name in ("cache-results","contention-matrix","benchmark-results","dma-results"):
        for r in rows(f"data/memory/{name}.csv"):
            close(int(r["ticks"])*1000/HZ,r["ms"],name+" timer")
            if float(r["ms"])>0: close(int(r["units"])*1000/float(r["ms"]),r["units_per_s"],name+" rate")
            if r.get("ms_per_picture"):
                close(float(r["ms"])/int(r["frames"]),r["ms_per_picture"],name+" picture")
                close((float(r["ms_per_picture"])/float(r["baseline_median_ms"])-1)*100,r["slowdown_pct"],name+" slowdown")
            n+=1
    print(f"Memory: {n} row conversions (overlapping tables, not distinct experiments)")
    net=rows("data/wifi/video-system.csv")
    require(Counter(r["strategy"] for r in net)==dict.fromkeys("ABCDE",2),"network arm coverage")
    for r in net: close(180/float(r["wall_s"]),r["decoded_fps"],"network wall FPS")
    for name,fetch,mvd in zip("ABCDE",(1.0198,1.0995,1.0847,1.0945,.8851),(44.0494,43.9795,44.3577,44.2170,44.1574)):
        rr=[r for r in net if r["strategy"]==name]
        require(round(mean(float(r["fetch_MB_s"]) for r in rr),4)==fetch,"network mean fetch "+name)
        require(round(mean(float(r["mvd_ms"]) for r in rr),4)==mvd,"network mean MVD "+name)
    print("Network-fed: ten wall rates and five paired strategy means verified")
    owner=load("data/hybrid/r157-trace-guards/owner.json")
    episode=load("data/hybrid/r157-trace-guards/episode.json")
    p=owner["player"]; ends=[r for r in owner["events"] if r["kind"]==0]
    require(p["shown"]==p["emitted"]==p["mvd_shown"]+p["pred_shown"]==38925,"hybrid frame accounting")
    require(len(ends)==p["holds"]==episode["observed_holds"]==62,"hybrid hold count")
    require(sum(r["duration_ms"] for r in ends)==sum(r["end"]["duration_ms"] for r in episode["holds"])==p["hold_ms"]==episode["observed_hold_ms"]==5629,"hybrid hold duration")
    require(owner["meta"]["natural_eof"]==owner["meta"]["finalized"]==1 and not owner["zero"],"hybrid receipt interpretation")
    require(owner["pool"]["acquire"]==owner["pool"]["release"] and owner["pool"]["peak"]<=owner["pool"]["cap"],"metadata pool")
    for name,r in load("player/evidence/final-results.json").items():
        require(int(r["hw_reconstructed"])==int(r["presentation_submissions"])==r["crc_matches"],name+" accounting")
        close((int(r["presentation_submissions"])-1)*1000/float(r["first_to_last_submission_ms"]),r["submission_fps"],name+" FPS")
        close(int(r["linear_free_min_bytes"])/2**20,r["min_free_linear_mib"],name+" MiB")
    player_meta=load("player/evidence/redecode-audit.json")
    for f in player_meta["fixtures"]:
        path=ROOT/f["reference"]
        require(hashlib.sha256(path.read_bytes()).hexdigest()==f["reference_sha256"]==f["fresh_reference_sha256"],"player re-decode "+f["file"])
        require(len(rows(f["reference"]))==sum(f["picture_counts"].values())==f["pictures"],"player fixture count")
    require(sum(f["pictures"] for f in player_meta["fixtures"])==7619,"player oracle total")
    print("Hybrid owner/event accounting and final player interval rates verified; 7,619 archived player reference CRCs checked against recorded regeneration hashes")
    print("Technical consistency checks passed")


def align16(n):
    return (n+15)//16*16


if __name__=="__main__":
    main()
