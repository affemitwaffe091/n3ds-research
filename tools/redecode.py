"""Optional fresh software references from original hash-matched media.

No physical hardware, downloads or media copies. FFmpeg and ffprobe required.
The normal offline verification does not call this script.
"""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import subprocess
import zlib

ROOT = Path(__file__).resolve().parents[1]
P = ROOT / "data/presentation"


def require(ok, label):
    if not ok:
        raise ValueError(label)


def digest(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024*1024), b""):
            h.update(chunk)
    return h.hexdigest()


def read(path):
    with path.open(newline="") as f:
        return list(csv.DictReader(f))


def metadata(path):
    return json.loads(path.read_text(encoding="utf-8"))


def source(base, item, key):
    path = (base/item["source"]).resolve()
    require(base in path.parents, "source path outside root")
    require(digest(path)==item[key], "input SHA-256 mismatch: "+item["source"])
    return path


def decode(path, width, height, count, *, raw=False):
    require(width > 0 and height > 0 and width%2==height%2==0, "NV12 geometry")
    size = width*height*3//2
    checks = []
    cmd = ["ffmpeg","-v","error","-xerror","-i",str(path),"-map","0:v:0","-an","-sn",
           "-fps_mode","passthrough","-pix_fmt","nv12","-f","rawvideo","-"]
    with subprocess.Popen(cmd, stdout=subprocess.PIPE) as proc:
        try:
            while True:
                frame = proc.stdout.read(size)
                if not frame:
                    break
                require(len(frame)==size, "truncated NV12 frame")
                checks.append(frame if raw else f"{zlib.crc32(frame):08x}")
                require(len(checks)<=count, "excess frames")
        except BaseException:
            proc.kill()
            raise
        require(proc.wait()==0, "FFmpeg failed")
    require(len(checks)==count, "unexpected decoded frame count")
    return checks


def ordering(path, count):
    cmd = ["ffprobe","-v","error","-select_streams","v:0","-show_frames",
           "-show_entries","frame=pkt_pos,pict_type","-of","json",str(path)]
    frames = json.loads(subprocess.check_output(cmd))["frames"]
    positions = sorted(int(r["pkt_pos"]) for r in frames)
    require(len(positions)==len(set(positions))==count, "ambiguous frame-to-packet identity")
    ordinal = {pos:i for i,pos in enumerate(positions)}
    return [(ordinal[int(r["pkt_pos"])],r["pict_type"],int(r["pkt_pos"])) for r in frames]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-root", type=Path, help="directory containing original relative source paths")
    parser.add_argument("--group",choices=("all","r131","presentation","player","fixture"),default="all")
    args = parser.parse_args()
    if args.group!="fixture":
        require(args.source_root is not None, "--source-root required for original external media")
        base = args.source_root.resolve()
    print(subprocess.check_output(["ffmpeg","-version"],text=True).splitlines()[0],flush=True)
    total=0
    if args.group in ("all","fixture"):
        f=ROOT/"research/independent-driver/host-core/fixtures"
        pixels=decode(f/"v019-idr64.264",64,64,1,raw=True)
        require(pixels[0]==(f/"v019-idr64.nv12").read_bytes(),"64x64 byte oracle mismatch")
        print("Fresh synthetic IDR: all 6,144 bytes matched",flush=True)
        total+=1
    if args.group in ("all","r131","presentation"):
        for item in metadata(P/"fixture-metadata.json")["fixtures"]:
            name=item["id"]
            if args.group=="r131" and name!="genuine1194":
                continue
            path=source(base,item,"sha256")
            n=sum(item["picture_counts"].values())
            c=decode(path,item["stream"]["width"],item["stream"]["height"],n)
            if name=="genuine1194":
                ref=read(P/"r131-oracle-order.csv")
                require(ordering(path,n)==[(int(r["decode"]),r["type"],int(r["packet_byte_position"])) for r in ref], "r131 ordering")
                require([int(r["display"]) for r in ref]==list(range(n)), "r131 display")
            elif name=="temporal120":
                ref=read(P/"redecoded-temporal120-crcs.csv")
                identities=ordering(path,n)
                pairs={i:(t,crc) for (i,t,_),crc in zip(identities,c)}
                require(len(ref)==n and pairs=={int(r["decode"]):(r["type"],r["crc32"]) for r in ref}, "temporal CRC/order")
                print(f"Fresh {name}: {n} CRCs with decode order matched",flush=True)
                total+=n
                continue
            else:
                ref=read(P/"redecoded-synthetic48-crcs.csv")
                require([int(r["display"]) for r in ref]==list(range(n)), "synthetic display")
            require(c==[r["crc32"] for r in ref],name+" CRC mismatch")
            total+=n
            print(f"Fresh {name}: {n} visible NV12 CRCs matched",flush=True)
    if args.group in ("all","player"):
        for item in metadata(ROOT/"player/evidence/redecode-audit.json")["fixtures"]:
            path=source(base,item,"source_sha256")
            n=item["pictures"]
            c=decode(path,item["stream"]["width"],item["stream"]["height"],n)
            ref=read(ROOT/item["reference"])
            require([int(r["picture"]) for r in ref]==list(range(1,n+1)), "player picture order")
            require(c==[r["crc32"] for r in ref],item["file"]+" CRC mismatch")
            print(f"Fresh {item['file']}: {n} visible NV12 CRCs matched",flush=True)
            total+=n
    print(f"Fresh software reference generation passed for {total} source pictures; no new physical runs.")


if __name__=="__main__":
    main()
