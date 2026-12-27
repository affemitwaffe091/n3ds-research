#!/usr/bin/env python3
"""Compare the compact predictor against pinned actual local FFmpeg source.
Host model isolates progressive spatial direct; no claim about ARM timing."""
import argparse,hashlib,pathlib,subprocess,tempfile
PINS = {'h264_direct.c': 'a8da4a41b1bcb1f09e5d8120504de6d4587b210f1cfb3e642bb5f7e265ec0ab6', 'mpegutils.h': '1737bbff44e947efe524f541b12c3275271d5089badb754de679087f42c8f576', 'h264_parse.h': '94183f879c57c55f84408e5d82e5bb2699744829caaf975a9d1e6c30e296f340'}
def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("--ffmpeg",type=pathlib.Path,required=True)
    parser.add_argument("--cc",default="gcc")
    a=parser.parse_args()
    root=pathlib.Path(__file__).resolve().parents[1]
    src=a.ffmpeg/"libavcodec"
    for name,pin in PINS.items():
        if hashlib.sha256((src/name).read_bytes()).hexdigest()!=pin:
            raise SystemExit("FFmpeg oracle source mismatch: "+name)
    with tempfile.TemporaryDirectory(prefix="r133-spatial-") as out:
        out=pathlib.Path(out)
        t=(src/"h264_direct.c").read_text()
        start=t.index("static void pred_spatial_direct_motion(")
        end=t.index("static void pred_temp_direct_motion(",start)
        (out/"stock-predictor.h").write_text(t[start:end])
        t=(src/"mpegutils.h").read_text()
        start=t.index("#define MB_TYPE_INTRA4x4");end=t.index("#define HAS_CBP",start)
        z=(src/"h264_parse.h").read_text()
        a2=z.index("static const uint8_t scan8[");b2=z.index("};",a2)+2
        (out/"stock-defs.h").write_text(t[start:end]+z[a2:b2]+"\n")
        for test in ("projection","spatial"):
            run=out/test
            subprocess.run([a.cc,"-O2","-g","-Wall","-Wextra","-Werror","-fsanitize=undefined",
              "-fno-sanitize-recover=all","-I"+str(root/"src"),"-I"+str(out),
              str(root/"test"/("test_r133_"+test+".c")),"-o",str(run)],check=True)
            subprocess.run([str(run)],check=True)
if __name__=="__main__":main()
