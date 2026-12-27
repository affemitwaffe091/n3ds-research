import json
from pathlib import Path
def noff(x,y):return y//4*7680+x//8*32+y%4*8+x%8
def xy(o):
 t=o//2;k,m=divmod(t,64)
 return (k%128*8+sum(((m>>(2*i))&1)<<i for i in range(3)),k//128*8+sum(((m>>(2*i+1))&1)<<i for i in range(3)))
def coord(x,y,W):
 X=2*((2*x+1)*960//(2*W));Y=(2*y+1)*1080//448
 return xy(noff(X,Y)-(1920*540 if y>=112 else 0))+xy(noff(X,Y//2))
def diff(a,b):return tuple(x-y for x,y in zip(a,b))
def plus(a,dx,i,dy,j):return tuple(p+q*i+r*j for p,q,r in zip(a,dx,dy))
ZERO=(0,0,0,0)
def pack(W,S,order,prefer):
 a=[[coord(x,y,W) for x in range(S)] for y in range(224)]
 seen=[bytearray(S) for _ in range(224)];rects=[]
 points=((x,y) for y in range(224) for x in range(S)) if order=="row" else ((x,y) for x in range(S) for y in range(224))
 for x,y in points:
  if seen[y][x]:continue
  base=a[y][x];bottom=112 if y<112 else 224
  dx=diff(a[y][x+1],base) if x+1<S else ZERO
  dy=diff(a[y+1][x],base) if y+1<bottom else ZERO
  maxw=1
  while x+maxw<S and not seen[y][x+maxw] and a[y][x+maxw]==plus(base,dx,maxw,ZERO,0):maxw+=1
  best=(1,1)
  for w in range(1,maxw+1):
   h=1
   while y+h<bottom and all(not seen[y+h][x+i] and a[y+h][x+i]==plus(base,dx,i,dy,h) for i in range(w)):h+=1
   score=lambda w,h:(w*h,w if prefer=="wide" else h)
   if score(w,h)>score(*best):best=(w,h)
  w,h=best
  # Rectangular affine interpolation at every output pixel must agree exactly.
  for j in range(h):
   for i in range(w):
    assert not seen[y+j][x+i] and a[y+j][x+i]==plus(base,dx,i,dy,j)
    seen[y+j][x+i]=1
  rects.append((x,y,w,h))
 assert all(all(row) for row in seen)
 # Verify reused strips map to the original native byte offsets.
 def inv(x,y):
  assert 0<=x<1024 and 0<=y<512
  m=sum((((x>>i)&1)<<(2*i))|(((y>>i)&1)<<(2*i+1)) for i in range(3))
  return 2*((y//8*128+x//8)*64+m)
 for z in range(0,W,S):
  shift=z*7680//W;assert shift%128==0
  for x,y,w,h in rects:
   for j in range(h):
    for i in range(w):
     a0,b0,c0,d0=a[y+j][x+i];X=2*((2*(z+x+i)+1)*960//(2*W));Y=(2*(y+j)+1)*1080//448
     assert inv(a0,b0)+(1920*540 if y+j>=112 else 0)+shift==noff(X,Y)
     assert inv(c0,d0)+shift==noff(X,Y//2)
 return {"width":W,"strip":S,"order":order,"prefer":prefer,"rectangles":len(rects),"geometry_bytes":32*len(rects),"total_drawn_rectangles":len(rects)*W//S,"max_area":max(w*h for x,y,w,h in rects),"verified_pixels":W*224}
if __name__=="__main__":
 rows=[pack(w,s,o,p) for w in (400,800) for s in (40,80,200,400) for o in ("row","column") for p in ("wide","tall")]
 Path("results.json").write_text(json.dumps(rows,indent=2))
 for w in (400,800):
  for s in (40,80,200,400):
   print(min((r for r in rows if r["width"]==w and r["strip"]==s),key=lambda r:r["rectangles"]))
