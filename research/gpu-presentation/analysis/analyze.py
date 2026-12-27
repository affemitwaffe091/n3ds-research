from pathlib import Path
import math,sys,struct,json,statistics,collections
sys.path.insert(0,'../matched-r127-flush')
import importlib.util
spec=importlib.util.spec_from_file_location('flush','../matched-r127-flush/analyze.py')
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
def stats(a):
 a=sorted(a)
 return {**{str(q):a[math.ceil(q*len(a)/100)-1] for q in (50,90,95,99,100)},'mean':statistics.mean(a)}
def analyze(path):
 b=path.with_suffix('.bin');summary=m.parse(path,b)
 binary=b.read_bytes()
 rows=[struct.unpack_from('<8I7Q',binary,80+i*88) for i in range(1194)]
 lines=path.read_text().splitlines()
 pic=[[int(i) for i in l.split()[1:]] for l in lines if l.startswith('pic ')]
 cache=[[int(i) for i in l.split()[1:]] for l in lines if l.startswith('cache ')]
 cadence=[[int(i) for i in l.split()[1:]] for l in lines if l.startswith('cadence ')]
 result=dict(file=path.name,summary=summary,ms={})
 metrics=result['ms']
 for i,key in enumerate(('prep','config','hw','cache','ack','verify','total'),8):
  metrics[key]=stats([m.ms(x[i]) for x in rows])
 for col,key in ((2,'gpu_including_transfer'),(4,'oracle'),(7,'ready_wait')):
  metrics[key]=stats([m.ms(x[col]) for x in pic])
 for col,key in ((1,'submit'),(2,'fence')):
  metrics[key]=stats([m.ms(x[col]) for x in cache])
 if cadence:
  assert len(cadence)==1194
  metrics['fence_interval']=stats([m.ms(y[1]-x[1]) for x,y in zip(cadence,cadence[1:])])
  result['vblank_delta_at_fence']=dict(collections.Counter((y[2]-x[2])%2**32 for x,y in zip(cadence,cadence[1:])))
  if all(c[-1] for c in cadence):
   for j,key in ((3,'p3d'),(4,'ppf'),(5,'clear')):metrics[key]=stats([x[j]/1000 for x in cadence])
 result['hw_over_33ms']=sum(m.ms(x[10])>1000/30 for x in rows)
 result['wall_minus_hw_ms']=summary['wall_s']*1000/1194-summary['mvd_observed_ms']
 result['lease_wait_ms']=struct.unpack_from('<I',binary,28)[0]/1000
 path.with_suffix('.analysis.json').write_text(json.dumps(result,indent=2))
 print(path.name,*[round(summary[k],4) if summary[k]!=None else None for k in ('wall_fps','mvd_observed_ms','gpu_ms','prep_ms','cache_guard_ms','rgb_max')],result['hw_over_33ms'])
 return result
for name in sys.argv[1:]:analyze(Path(name))
