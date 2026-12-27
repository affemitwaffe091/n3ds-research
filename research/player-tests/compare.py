#!/usr/bin/env python3
"""Compare uninterrupted verification run to the same file's FFmpeg NV12 reference."""
import csv,sys
from pathlib import Path
ref=list(csv.DictReader(Path(sys.argv[1]).open()))
rows=list(csv.reader(Path(sys.argv[2]).open()))
actual=[row for row in rows if row and row[0]=='frame']
summ=[row for row in rows if row and row[0]=='summary']
bad=[]
for i,(a,b) in enumerate(zip(ref,actual),1):
    if int(b[1])!=i or a['crc32'].lower()!=b[2].lower():
        bad.append(i)
print(f"expected={len(ref)} actual={len(actual)} mismatches={len(bad)} first={bad[:10]}")
if len(summ)!=1 or int(summ[0][3])!=0 or int(summ[0][1])!=len(actual) or len(ref)!=len(actual) or bad:
    raise SystemExit(1)
