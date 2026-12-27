import sys,json,subprocess
from pathlib import Path
w=int(sys.argv[1])
b=Path(f'pattern{w}.bgr').read_bytes()
a=Path(f'pattern{w}.rgba').read_bytes()
assert len(a)==w*240*4 and len(b)==w*240*3
def clip(v):return max(0,min(255,(v+128)>>8))
errors=0;transfer=0;bars=0;transitions=0;duplicates=0
for x in range(w):
 for y in range(240):
  p=x*240+239-y
  pix=b[3*p:3*p+3]
  transfer+=pix!=a[4*p+1:4*p+4]
  j=y-8
  if not 0<=j<224:
   bars+=int(any(pix));continue
  l=(220 if x%2 else 30) if j<48 else (210 if x<w//4 else 45) if j<128 else (x*73+j*31)%210+20
  u,v=((-48,32) if x<w//2 else (52,-28)) if 48<=j<128 else (0,0)
  t=298*(l-16)
  exp=[clip(t+516*u),clip(t-100*u-208*v),clip(t+409*v)]
  errors=max(errors,*[abs(e-o) for e,o in zip(exp,pix)])
  if j==20 and x:transitions+=abs(pix[1]-b[3*(p-240)+1])>160
 if x%2:duplicates+=b[x*720:(x+1)*720]==b[(x-1)*720:x*720]
d=dict(width=w,height=240,active=w*224,transitions=transitions,duplicated_pairs=duplicates,border_bad=bars,transfer_bad=transfer,max_rgb_error=errors)
print(d);Path(f'pattern{w}.json').write_text(json.dumps(d,indent=2))
assert not (duplicates or bars or transfer) and transitions==w-1 and errors<=8
