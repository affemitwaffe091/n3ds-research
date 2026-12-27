"""Read the independent, owner-populated compact confirmation end receipt.
Existing raw log analyzer remains independently strict."""
import struct
from pathlib import Path
KEYS="magic version mode complete planned_count planned_ms planned_shown planned_ok capacity_count pool_count player_count n lost request actual geometry vram cap used peak acquire release recycle exhaust bad teardown shown emitted skipped decoder_skips intentional reset_drops resets holds hold_ms audio_errors dsp_frames dsp_fallbacks mvd_shown pred_shown mvd_dropped pred_dropped".split()
assert len(KEYS)==42

def read(path: Path, mode: int, shown: int=960, low_ms: int=31900, high_ms: int=32500):
    b=path.read_bytes()
    if len(b)<168:raise ValueError("short owner receipt")
    d=dict(zip(KEYS,struct.unpack_from("<42I",b)))
    if (d["magic"]!=0x38333152 or d["version"]!=1 or d["mode"]!=mode or mode not in (0,2) or
        any(d[k]!=1 for k in ("complete","planned_count","planned_ok","capacity_count","pool_count","player_count")) or
        not low_ms<=d["planned_ms"]<=high_ms or d["planned_shown"]!=shown or d["lost"] or
        d["n"]>256 or len(b)!=168+16*d["n"]):
        raise ValueError("invalid arm owner receipt identity/coverage")
    if ([d[k] for k in ("request","actual","geometry","vram","cap") ]!=[48,48,16,8,28] or
        not 0<d["peak"]<=d["cap"] or not d["acquire"] or d["acquire"]!=d["release"] or
        d["recycle"]>d["acquire"] or d["teardown"]>d["release"] or
        any(d[k] for k in ("used","exhaust","bad","skipped","decoder_skips","intentional","reset_drops","resets","audio_errors","dsp_fallbacks","mvd_dropped","pred_dropped")) or
        d["shown"]!=d["planned_shown"] or d["emitted"]<d["shown"] or not d["dsp_frames"] or
        d["mvd_shown"]+d["pred_shown"]!=d["shown"]):
        raise ValueError("owner capacity/pool/render/audio invariant failed")
    start=None;count=total=0;events=[];last=-1
    for i,(wall,media,kind,ms) in enumerate(struct.iter_unpack("<4I",b[168:])):
        if wall<last or kind not in (0,1,2) or (kind==2 and i!=d["n"]-1):
            raise ValueError("invalid hold order")
        last=wall
        if kind==1:
            if start is not None or ms:raise ValueError("duplicate or nonzero hold start")
            start=wall;count+=1
        else:
            if start is None or wall-start!=ms:raise ValueError("unbound hold end")
            start=None;total+=ms
        events.append(dict(wall_ms=wall,media_ms=media,kind=kind,duration_ms=ms))
    if start is not None or count!=d["holds"] or total!=d["hold_ms"]:
        raise ValueError("hold/owner totals disagree")
    d["events"]=events
    d["max_hold_ms"]=max((e["duration_ms"] for e in events),default=0)
    return d

def reconcile_log(owner,text):
    """Every observed raw summary and hold event must agree with the
    independently captured owner values; missing lines remain named gaps."""
    import re
    patterns=[
        (r"^r132 planned stop mode=4 media=([\d.]+) shown=(\d+) complete=(\d+)$",
         lambda x:(round(float(x[0])*1000),int(x[1]),int(x[2])),
         (owner["planned_ms"],owner["planned_shown"],1)),
        (r"^r119 pool requested=(\d+) actual=(\d+) geometry=(\d+) vram=(\d+) .*?$",
         lambda x:tuple(map(int,x)),tuple(owner[k] for k in ("request","actual","geometry","vram"))),
        (r"^r121 pool final cap=(\d+) used=(\d+) peak=(\d+) acquire=(\d+) release=(\d+) recycle=(\d+) exhaust=(\d+) bad=(\d+) teardown=(\d+)$",
         lambda x:tuple(map(int,x)),tuple(owner[k] for k in ("cap","used","peak","acquire","release","recycle","exhaust","bad","teardown"))),
        (r"^r40 result mode=\d+ intentional=(\d+) reset_drops=(\d+) resets=(\d+) holds=(\d+) hold_ms=(\d+)$",
         lambda x:tuple(map(int,x)),tuple(owner[k] for k in ("intentional","reset_drops","resets","holds","hold_ms"))),
        (r"^r88 player result groups=\d+ emitted=(\d+) shown=(\d+) skipped=(\d+) mvd_shown=(\d+) pred_shown=(\d+) mvd_dropped=(\d+) pred_dropped=(\d+)$",
         lambda x:tuple(map(int,x)),tuple(owner[k] for k in ("emitted","shown","skipped","mvd_shown","pred_shown","mvd_dropped","pred_dropped"))),
    ]
    n_missing=0
    for pattern,parse,expected in patterns:
        rows=re.findall(pattern,text,re.M)
        if not rows:n_missing+=1;continue
        if len(rows)!=1 or parse(rows[0])!=expected:
            raise ValueError("raw footer contradicts owner")
    # Match possibly incomplete raw hold-transition records in order.
    # Absolute wall clock vs relative receipt have one common modular offset.
    raw=re.findall(r"^r119 hold media=([\d.]+) active=([01]) wall_ms=(\d+) duration_ms=(\d+) ring=\d+$",text,re.M)
    pos=0;offset=None
    for media,kind,wall,ms in raw:
        media=round(float(media)*1000);kind=int(kind);wall=int(wall);ms=int(ms)
        while pos<len(owner["events"]):
            e=owner["events"][pos];pos+=1
            base=(wall-e["wall_ms"])&0xffffffff
            if (e["kind"]==kind and e["duration_ms"]==ms and abs(e["media_ms"]-media)<=1 and (offset is None or base==offset)):
                offset=base;break
        else:raise ValueError("raw hold transition contradicts ordered owner events")
    return dict(raw_missing_footer_count=n_missing,raw_hold_events=len(raw),
                recorded_drops=sum(map(int,re.findall(r"^debug log: dropped (\d+) lines \(SD writer lag\)$",text,re.M))))
