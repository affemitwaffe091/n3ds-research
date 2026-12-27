"""Run self-contained C/Python host checks; optional pinned FFmpeg oracle.

Requires a C11 compiler (cc), Python 3.9+, POSIX host. No console access.
"""
import argparse
import os
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
HYBRID = ROOT / "research/hybrid-decoder/r158"
PLAYER = ROOT / "research/player-tests"


def run(argv, cwd=None, env=None):
    subprocess.run(argv, cwd=cwd, env=env, check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ffmpeg", type=Path, help="exact source tree for spatial-direct oracle")
    parser.add_argument("--cc", default="cc")
    args = parser.parse_args()
    for name in ("test_host.py", "test_later.py"):
        run([sys.executable, "-B", str(ROOT / "research/independent-driver/host-core" / name)],
            env={**os.environ, "CC": args.cc})
    n = 0
    with tempfile.TemporaryDirectory(prefix="n3ds-host-tests-") as tmp:
        exe = str(Path(tmp) / "test")
        for f in sorted((HYBRID/"test").glob("test_*.c")):
            if f.stem == "test_r133_spatial":
                continue
            flags = ["-I"+str(HYBRID/d) for d in ("src","vp","test","test/r131-host")]
            sources = [str(f)]
            if f.stem=="test_r131_heap":
                sources.append(str(HYBRID/"vp/r131_heap.c"))
            run([args.cc,"-std=c11","-O2","-Wall","-Wextra",*flags,*sources,"-o",exe,"-lm"])
            run([exe],cwd=tmp)
            n += 1
        for f in sorted((HYBRID/"test").glob("test_*.py")):
            run([sys.executable,"-B",str(f)],cwd=HYBRID)
        for f in ("host_pixels.c","ani-scale-test.c"):
            run([args.cc,"-std=c11","-O2","-Wall","-Wextra","-I"+str(PLAYER/"include"),str(PLAYER/f),"-o",exe,"-lm"])
            run([exe],cwd=tmp)
    print(f"Passed {n} self-contained hybrid C tests, two Python suites and two player programs.")
    if args.ffmpeg:
        run([sys.executable,"-B",str(HYBRID/"tools/test-r133-spatial.py"),
             "--ffmpeg",str(args.ffmpeg.resolve()),"--cc",args.cc])
    else:
        print("Spatial-direct comparison not run: supply --ffmpeg with the exact source hashes.")


if __name__=="__main__":
    main()
