"""Run all offline checks using only Python 3.9+ and the repository contents."""
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parent

if __name__ == "__main__":
    for script in ("tools/verify_mvd.py", "player/verify.py", "tools/test_layout.py", "tools/verify_archive.py", "tools/verify_modules.py", "tools/verify_lifecycle.py", "tools/verify_technical.py", "tools/test_verification.py"):
        print(f"\nRunning {script}", flush=True)
        subprocess.run([sys.executable, "-B", str(ROOT / script)], check=True)
