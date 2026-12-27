"""Synthetic parser controls only; these strings are NOT device receipts."""
import importlib.util
from pathlib import Path
import unittest

spec=importlib.util.spec_from_file_location('r134_probe_analyze',Path(__file__).resolve().parents[1]/'tools'/'r134_probe_analyze.py')
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)

def make():
    lines=[]
    for i in range(4):
        lines.append(f'r134 isolated oracle case={i} pixels=179200 mismatches=0 max_component=0 first=4294967295 vertices=4 batches=1 ref_ms=3 test_ms=2 pack_ms=0.5')
    lines.append('r134 isolated probe pass=1')
    for i,v in enumerate(m.ORDER):
        lines.append(f'r135 owner DMA arm={i} overlap={v} pass=1 submit_ms={2-v} cpu_ms=2 fence_ms=0 elapsed_ms={4-v} digest=0134abcd')
    lines.append('r135 isolated owner DMA pass=1')
    for width,size in ((800,344064),(480,195840)):
        for i,v in enumerate(m.ORDER):
            lines.append(f'r137 extraction width={width} arm={i} optimized={v} bytes={size} exact=1 source_invalidate_ms=1 extract_ms={5-v}')
    lines.append('r137 isolated synthetic extraction pass=1')
    lines.append('r134 hardware suite mode=4 vertex=1 dma=1 extraction=1 marker_retired=1')
    return '\n'.join(lines)+'\n'

class Proof(unittest.TestCase):
    def verify(self,text):return m.analyze(text,b'4\n',b'4\n')
    def test_complete(self):
        r=self.verify(make())
        self.assertTrue(all(r[k]['qualified'] for k in ('vertex','dma','extraction')))
        self.assertEqual(r['dma']['elapsed']['matched_old_minus_candidate_ms'],[1]*4)
        self.assertEqual(r['extraction']['800']['extraction']['paired_median_savings_ms'],1)
    def test_independent_refusal(self):
        s='\n'.join(x for x in make().splitlines() if not x.startswith('r134 isolated oracle case='))
        s=s.replace('r134 isolated probe pass=1','r134 isolated probe pass=0').replace('vertex=1','vertex=0')
        r=self.verify(s)
        self.assertFalse(r['vertex']['qualified'])
        self.assertTrue(r['dma']['qualified'])
        self.assertTrue(r['extraction']['qualified'])
    def test_partial(self):
        for needle in ('r134 isolated oracle case=2','r135 owner DMA arm=3','r137 extraction width=480 arm=5','r134 hardware suite'):
            s='\n'.join(x for x in make().splitlines() if not x.startswith(needle))
            with self.assertRaises(ValueError):self.verify(s)
    def test_bad_rows(self):
        for a,b in [('mismatches=0','mismatches=1'),('cpu_ms=2','cpu_ms=7'),('digest=0134abcd','digest=00000000'),
                    ('optimized=1','optimized=2'),('bytes=344064','bytes=344065'),('marker_retired=1','marker_retired=0')]:
            with self.assertRaises(ValueError):self.verify(make().replace(a,b,1))
    def test_bad_marker(self):
        with self.assertRaises(ValueError):m.analyze(make(),b'4\n',b'3\n')

if __name__=='__main__':unittest.main()
