#!/usr/bin/env python3
"""Compare display-order NV12 frames with a retained FFmpeg SHA-256 oracle.
A matching file proves pixel agreement, not hardware provenance.
"""
import argparse, hashlib, json
from pathlib import Path
def expected(entry):
    path=Path(entry["reference_framehash"])
    data=path.read_bytes()
    if hashlib.sha256(data).hexdigest()!=entry["reference_sha256"]:
        raise ValueError("reference manifest mismatch")
    rows=[line.split(",") for line in data.decode().splitlines() if line.strip() and not line.startswith("#")]
    if len(rows)!=entry["frames"]: raise ValueError("reference frame count mismatch")
    out=[]
    for row in rows:
        digest=row[-1].strip()
        if len(digest)!=64 or int(row[4])!=entry["frame_bytes"]:
            raise ValueError("invalid reference frame")
        int(digest,16)
        out.append(digest)
    return out
def compare(path,entry):
    ref=expected(entry)
    n=entry["frame_bytes"]
    frames=[];partial=0
    with path.open("rb") as f:
        for i in range(len(ref)):
            raw=f.read(n)
            if len(raw)!=n:
                partial=len(raw)
                break
            digest=hashlib.sha256(raw).hexdigest()
            frames.append({"display_index":i,"exact":digest==ref[i],"sha256":digest})
        extra=path.stat().st_size-len(frames)*n-partial
    return {"frames":frames,"expected_frames":len(ref),"actual_complete_frames":len(frames),"partial_bytes":partial,
        "trailing_bytes":extra,"exact":len(frames)==len(ref) and not partial and not extra and all(x["exact"] for x in frames),
        "qualification_note":"Frame equality does not establish hardware provenance."}
def main():
    a=argparse.ArgumentParser()
    a.add_argument("fixture");a.add_argument("raw",type=Path);a.add_argument("--manifest",type=Path,default=Path(__file__).with_name("sequence-manifest.json"))
    a.add_argument("--out",type=Path)
    args=a.parse_args();m=json.loads(args.manifest.read_text())
    report=compare(args.raw,m[args.fixture])
    s=json.dumps(report,indent=2)+"\n"
    if args.out:args.out.write_text(s)
    else:print(s,end="")
    return 0 if report["exact"] else 1
if __name__=="__main__": raise SystemExit(main())
