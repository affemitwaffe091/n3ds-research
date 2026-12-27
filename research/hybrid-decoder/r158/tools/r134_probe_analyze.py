#!/usr/bin/env python3
"""Analyze the three isolated r134 QA probes; never infer a pass from partial log.
No live player, decoded-media throughput, or whole-device offload claims."""
import argparse
import json
import re
import statistics
from pathlib import Path

ORDER = [0, 1, 1, 0, 1, 0, 0, 1]
NUM = r"([0-9]+(?:\.[0-9]+)?)"

VERT = re.compile(
    r"^r134 isolated oracle case=(\d+) pixels=(\d+) mismatches=(\d+) "
    r"max_component=(\d+) first=(\d+) vertices=(\d+) batches=(\d+) "
    rf"ref_ms={NUM} test_ms={NUM} pack_ms={NUM}$", re.M)
DMA = re.compile(
    r"^r135 owner DMA arm=(\d+) overlap=(\d+) pass=(\d+) "
    rf"submit_ms={NUM} cpu_ms={NUM} fence_ms={NUM} elapsed_ms={NUM} "
    r"digest=([a-f0-9]{8})$", re.M)
YUV = re.compile(
    r"^r137 extraction width=(\d+) arm=(\d+) optimized=(\d+) bytes=(\d+) exact=(\d+) "
    rf"source_invalidate_ms={NUM} extract_ms={NUM}$", re.M)

def paired_stats(rows, index, mode_index):
    """Four time-adjacent AB/BA pairs; never aggregate across output sizes."""
    a = [row[index] for row in rows if row[mode_index] == 0]
    b = [row[index] for row in rows if row[mode_index] == 1]
    diffs = []
    for left, right in zip(rows[::2], rows[1::2]):
        old, new = (left, right) if left[mode_index] == 0 else (right, left)
        diffs.append(round(old[index]-new[index], 3))
    return dict(old_median_ms=statistics.median(a), candidate_median_ms=statistics.median(b),
                matched_old_minus_candidate_ms=diffs, paired_median_savings_ms=statistics.median(diffs))

def analyze(text, marker, done):
    if marker != b"4\n" or done != marker:
        raise ValueError("invalid or unretired suite marker")
    foot = re.findall(r"^r134 hardware suite mode=4 vertex=([01]) dma=([01]) extraction=([01]) marker_retired=1$", text, re.M)
    if len(foot) != 1:
        raise ValueError("unique completed suite receipt missing")
    v_ok, d_ok, y_ok = map(int, foot[0])
    def terminal(regex, wanted):
        m = re.findall(regex, text, re.M)
        if m != [str(wanted)]:
            raise ValueError("probe terminal disagreement or missing receipt")
    terminal(r"^r134 isolated probe pass=([01])$", v_ok)
    terminal(r"^r135 isolated owner DMA pass=([01])$", d_ok)
    terminal(r"^r137 isolated synthetic extraction pass=([01])$", y_ok)
    vr = [tuple(map(int, x[:7])) + tuple(map(float, x[7:])) for x in VERT.findall(text)]
    dr = [tuple(map(int, x[:3])) + tuple(map(float, x[3:7])) + (x[7],) for x in DMA.findall(text)]
    yr = [tuple(map(int, x[:5])) + tuple(map(float, x[5:])) for x in YUV.findall(text)]
    result = dict(scope="isolated owned synthetic buffers only", marker_retired=True)

    def wrote_all(prefix, rows):
        if len(re.findall(r"^"+re.escape(prefix), text, re.M)) != len(rows):
            raise ValueError("malformed or incomplete probe row "+prefix)
    wrote_all("r134 isolated oracle case=", vr)
    wrote_all("r135 owner DMA arm=", dr)
    wrote_all("r137 extraction width=", yr)
    for i, row in enumerate(vr):
        case, pixels, mismatches, component, first, vertices, batches, ref, test, pack = row
        if (case != i or pixels != 800*224 or not 0 <= mismatches <= pixels or component > 255 or
            not 0 < vertices <= 8192 or vertices % 4 or not 1 <= batches <= 4 or pack > test or
            (mismatches == 0 and (component != 0 or first != 4294967295)) or
            (mismatches != 0 and (component == 0 or first >= pixels))):
            raise ValueError("vertex oracle row invalid")
        if mismatches and i != len(vr)-1:
            raise ValueError("vertex advanced after failed oracle")
    if len(vr) > 4 or (v_ok and (len(vr) != 4 or any(row[2] for row in vr))):
        raise ValueError("vertex success without all exact cases")
    result["vertex"] = dict(qualified=bool(v_ok), rows=[dict(case=r[0], exact=r[2]==0,
        mismatched_pixels=r[2], max_component_delta=r[3], vertices=r[5], batches=r[6],
        reference_ms=r[7], candidate_ms=r[8], pack_ms=r[9]) for r in vr])
    if not v_ok:
        result["vertex"]["status"]="refused_or_oracle_mismatch"

    for i, row in enumerate(dr):
        arm, mode, ok, submit, cpu, fence, elapsed, digest = row
        if i >= len(ORDER) or arm != i or mode != ORDER[i] or ok not in (0,1):
            raise ValueError("DMA order invalid")
        if ok and (digest == "00000000" or abs(elapsed - submit - cpu - fence) > 0.006):
            raise ValueError("DMA digest or duration invalid")
        if not ok and i != len(dr)-1:
            raise ValueError("DMA advanced after failed verification")
    if d_ok and (len(dr) != 8 or not all(r[2] for r in dr) or len({r[7] for r in dr}) != 1):
        raise ValueError("DMA success without complete identical transfers")
    result["dma"] = dict(qualified=bool(d_ok), rows=len(dr))
    if d_ok:
        result["dma"].update(elapsed=paired_stats(dr, 6, 1),
                             submit=paired_stats(dr, 3, 1),
                             cpu=paired_stats(dr, 4, 1),
                             fence=paired_stats(dr, 5, 1), digest=dr[0][7])
    else:
        result["dma"]["status"]="refused_or_oracle_mismatch"

    for i, row in enumerate(yr):
        width, arm, mode, size, exact, cold, extraction = row
        group, index = divmod(i, 8)
        if (group > 1 or width != [800,480][group] or arm != index or mode != ORDER[index] or
            size != [344064,195840][group] or exact not in (0,1)):
            raise ValueError("YUV order or footprint invalid")
        if not exact and i != len(yr)-1:
            raise ValueError("YUV continued after mismatch")
    if y_ok and (len(yr) != 16 or not all(r[4] for r in yr)):
        raise ValueError("YUV success without 16 exact rows")
    result["extraction"] = dict(qualified=bool(y_ok), rows=len(yr))
    if y_ok:
        for i,width in enumerate((800,480)):
            rows = yr[i*8:(i+1)*8]
            result["extraction"][str(width)] = dict(extraction=paired_stats(rows,6,2),
                invalidate=paired_stats(rows,5,2), bytes=rows[0][3])
    else:
        result["extraction"]["status"]="refused_or_oracle_mismatch"
    return result

def main():
    p=argparse.ArgumentParser()
    p.add_argument("log",type=Path)
    p.add_argument("marker_readback",type=Path)
    p.add_argument("done",type=Path)
    a=p.parse_args()
    print(json.dumps(analyze(a.log.read_text(errors="strict"), a.marker_readback.read_bytes(), a.done.read_bytes()), indent=2))

if __name__=="__main__":
    main()
