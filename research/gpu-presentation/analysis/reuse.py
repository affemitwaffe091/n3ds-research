import json
def coord(x,y):
 X=2*((2*x+1)*960//1600);Y=(2*y+1)*1080//448
 def p(x,y,o):
  t=((y//4)*7680+x//8*32+y%4*8+x%8-o)//2
  a=t//64%128*8;b=t//8192*8
  for i in range(3):a+=((t>>(2*i))&1)<<i;b+=((t>>(2*i+1))&1)<<i
  return a,b
 return p(X,Y,1920*540 if y>=112 else 0)+p(X,Y//2,0)
m=[[coord(x,y) for x in range(800)] for y in range(224)]
def diff(a,b):return tuple(x-y for x,y in zip(a,b))
def rect(x,y):
 a=m[y][x];b=m[y][x+1];c=m[y+1][x];d=m[y+1][x+1]
 if diff(a,b)!=diff(c,d):return None
 return a,b,c,d
r={}
for w in (40,80,160,200,400):
 matches=0;slots=set();total=0
 for y in range(0,224,2):
  for x in range(w,800,2):
   src=rect(x%w,y);dst=rect(x,y)
   if dst is None:continue
   total+=1
   if src is None:continue
   shift=24*(x//w)*(w//40)
   if all(diff(q,p)==(shift,0,shift,0) for q,p in zip(dst,src)):matches+=1;slots.add((x%w,y))
 r[w]=dict(matches=matches,eligible=total,distinct_base=len(slots),storage_lower_bound_bytes=(44909-matches)*32,draw_groups=800//w)
print(r);open('reuse.json','w').write(json.dumps(r,indent=2))
