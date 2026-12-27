"""Negative regression checks on temporary copies of archived records."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT=Path(__file__).resolve().parents[1]


def reject(base, script, target, change, expected):
    path=base/target
    old=path.read_bytes()
    try:
        path.write_bytes(change(old))
        result=subprocess.run([sys.executable,"-B",str(base/script)],capture_output=True,text=True)
        if result.returncode==0 or expected not in result.stderr:
            raise AssertionError(f"{target}: wrong rejection: {result.stderr}")
        print(f"Rejected {target}: {expected}")
    finally:
        path.write_bytes(old)


def substitute(a,b):
    def replace(data):
        if a not in data:
            raise AssertionError("mutation input changed")
        return data.replace(a,b,1)
    return replace


def main():
    with tempfile.TemporaryDirectory(prefix="n3ds-corruption-") as tmp:
        base=Path(tmp)
        for directory in ("tools","data/mvd","data/presentation","data/memory/lifecycle","player/evidence/reference"):
            shutil.copytree(ROOT/directory,base/directory)
        for script in ("tools/verify_mvd.py","tools/verify_lifecycle.py"):
            subprocess.run([sys.executable,"-B",str(base/script)],check=True,stdout=subprocess.DEVNULL)
        reject(base,"tools/verify_mvd.py","data/mvd/r131-verification.csv",
               substitute(b"57dcef7b",b"57dcef7a"),"oracle mismatch display 0")
        reject(base,"tools/verify_mvd.py","data/presentation/r131-oracle-order.csv",
               substitute(b"57dcef7b",b"57dcef7a"),"oracle digest")
        reject(base,"tools/verify_lifecycle.py","data/memory/lifecycle/internal/178-hardware-start.csv",
               substitute(b"502,0.002",b"502,0.003"),"tick conversion")
        reject(base,"tools/verify_lifecycle.py","data/memory/lifecycle/summary.json",
               substitute(b"562.026",b"562.027"),"duration mismatch")
        reject(base,"tools/verify_lifecycle.py","data/memory/lifecycle/internal/178-hardware-start.csv",
               substitute(b"menu.first.frame",b"menu.first.invalid"),"required event missing")
    print("Five deliberately corrupted archive copies rejected.")


if __name__=="__main__":
    main()
