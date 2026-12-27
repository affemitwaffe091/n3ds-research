#!/usr/bin/env python3
"""Validate records, compare raw output, and report observations without promoting source labels into proof."""
import argparse, collections, hashlib, json, math, re, statistics, struct, zlib
from pathlib import Path
MAX_RECORD=20+65536+8*1024*1024+8
NAME=re.compile(r"S([0-9]{6})\.BIN",re.I)
def read_record(path):
    if path.stat().st_size>MAX_RECORD:
        raise ValueError("record exceeds limit")
    data=path.read_bytes()
    if len(data)<28: raise ValueError("short record")
    magic,version,stage,nmeta,nraw=struct.unpack_from("<4s4I",data)
    match=NAME.fullmatch(path.name)
    if magic!=b"MV48" or version!=1 or not match or stage!=int(match[1]) or not stage:
        raise ValueError("invalid record header or stage")
    if not 0<nmeta<=65536 or nraw>8*1024*1024 or len(data)!=28+nmeta+nraw:
        raise ValueError("incomplete or oversized record")
    if data[-8:-4]!=b"DONE" or zlib.crc32(data[:-8])!=struct.unpack_from("<I",data,len(data)-4)[0]:
        raise ValueError("missing commit marker or CRC mismatch")
    meta=json.loads(data[20:20+nmeta])
    if not isinstance(meta,dict): raise ValueError("metadata must be an object")
    if meta.get("origin") not in {"synthetic","software","managed-hardware","independent-hardware","observation"}:
        raise ValueError("unrecognized origin")
    return stage,meta,data[20+nmeta:-8]
def sha(b): return hashlib.sha256(b).hexdigest()
def analyze(directory,manifest):
    results=[]; invalid=[]; timing=collections.defaultdict(list)
    for path in sorted(directory.iterdir()):
        if not path.is_file() or not NAME.fullmatch(path.name): continue
        try: stage,m,raw=read_record(path)
        except (ValueError,OSError) as exc:
            invalid.append({"file":path.name,"reason":str(exc)});continue
        row={"stage":stage,"metadata":m,"sample_bytes":len(raw),"sha256":sha(raw) if raw else None,"reference":None}
        name=m.get("fixture")
        reference=manifest.get(name) if isinstance(name,str) else None
        if reference is not None and raw:
            r=Path(reference["reference"]).read_bytes()
            if sha(r)!=reference["sha256"]: raise ValueError("reference hash mismatch: "+name)
            row["reference"]={"expected_bytes":len(r),"exact":r==raw,
                "mismatch_bytes":sum(x!=y for x,y in zip(r,raw))+abs(len(r)-len(raw))}
        duration=m.get("duration_us")
        if type(duration) in (float,int) and math.isfinite(duration) and duration>0 and isinstance(name,str):
            if row["reference"] and row["reference"]["exact"] and m.get("guard_ok") is True and m.get("input_unchanged") is True and m.get("outcome")=="success":
                timing[(m["origin"],name)].append(duration)
        results.append(row)
    summaries=[]
    for (origin,fixture),times in sorted(timing.items()):
        s=sorted(times)
        summaries.append({"origin":origin,"fixture":fixture,"n":len(s),"min_us":s[0],"median_us":statistics.median(s),
            "p95_us":s[math.ceil(.95*len(s))-1],"max_us":s[-1]})
    return {"records":results,"invalid_records":invalid,"timing_by_reported_origin":summaries,
        "qualification_note":"Record origin is producer-reported. CRC and oracle equality do not authenticate physical execution. Synthetic and software data are never evidence of hardware decoding."}
def main():
    a=argparse.ArgumentParser()
    a.add_argument("directory",type=Path);a.add_argument("--manifest",type=Path,required=True);a.add_argument("--out",type=Path,required=True)
    args=a.parse_args();manifest=json.loads(args.manifest.read_text())
    report=analyze(args.directory,manifest)
    args.out.mkdir(parents=True,exist_ok=True)
    (args.out/"report.json").write_text(json.dumps(report,indent=2,allow_nan=False)+"\n")
    lines=["# v048 evidence report","",report["qualification_note"],"",
        f'Valid records: {len(report["records"])}; invalid: {len(report["invalid_records"])}',"",
        "| Stage | Reported origin | Fixture | Sample bytes | Reference exact |","|---|---|---|---:|---|"]
    for row in report["records"]:
        m=row["metadata"];ref=row["reference"]
        lines.append(f'| {row["stage"]} | {m["origin"]} | {m.get("fixture","—")} | {row["sample_bytes"]} | {ref["exact"] if ref else "not checked"} |')
    lines+=["","## Timing summaries", "", "| Origin | Fixture | n | Median µs | P95 µs |","|---|---|---:|---:|---:|"]
    for s in report["timing_by_reported_origin"]:
        lines.append(f'| {s["origin"]} | {s["fixture"]} | {s["n"]} | {s["median_us"]} | {s["p95_us"]} |')
    lines+=["","## Invalid records"]
    lines += [f'- {r["file"]}: {r["reason"]}' for r in report["invalid_records"]]
    (args.out/"report.md").write_text("\n".join(lines)+"\n")
    print(f'{len(report["records"])} valid, {len(report["invalid_records"])} invalid')
if __name__=="__main__": main()
