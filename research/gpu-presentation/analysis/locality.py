from collections import OrderedDict
from pathlib import Path
import json
# Approximation only. One 128-byte tile line per cache entry, separate Y/UV.
def address(x,y):
 X=2*((2*x+1)*960//1600);Y=(2*y+1)*1080//448
 def p(x,y):return ((y//4)*7680+x//8*32+y%4*8+x%8)//128
 return p(X,Y),p(X,Y//2)
t=[[address(x,y) for x in range(800)] for y in range(224)]
def estimate(w,cap):
 cache=[OrderedDict(),OrderedDict()];miss=[0,0]
 for x0 in range(0,800,w):
  for y in range(0,224,2):
   for x in range(x0,x0+w,2):
    for yy in (y,y+1):
     for xx in (x,x+1):
      for ch,line in enumerate(t[yy][xx]):
       c=cache[ch]
       if line in c:c.move_to_end(line)
       else:
        miss[ch]+=1;c[line]=1
        if len(c)>cap:c.popitem(last=False)
 return dict(luma=miss[0],uv=miss[1],bytes=sum(miss)*128)
d={c:{w:estimate(w,c) for w in [40,80,200,400,800]} for c in [4,8,16,32,64,128]}
print({c:[v['bytes'] for v in m.values()] for c,m in d.items()})
Path('tile-locality-model.json').write_text(json.dumps({'model':'separate, fully associative LRU, 128 bytes/line, 2x2 quad order, no prefetch. Not measured PICA traffic','lines_per_plane':d},indent=2))
