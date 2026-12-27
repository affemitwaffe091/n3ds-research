import importlib.util
import pathlib
import struct
import tempfile
import unittest
spec=importlib.util.spec_from_file_location('wire',pathlib.Path(__file__).resolve().parents[1]/'tools'/'r138_receipt.py')
wire=importlib.util.module_from_spec(spec);spec.loader.exec_module(wire)
class T(unittest.TestCase):
    def make(self):
        x=[0]*42
        vals=dict(magic=0x38333152,version=1,mode=2,complete=1,planned_count=1,planned_ms=32021,
          planned_shown=960,planned_ok=1,capacity_count=1,pool_count=1,player_count=1,n=2,
          request=48,actual=48,geometry=16,vram=8,cap=28,peak=5,acquire=402,release=402,
          recycle=397,teardown=5,shown=960,emitted=980,holds=1,hold_ms=200,dsp_frames=1533,mvd_shown=607,pred_shown=353)
        for k,v in vals.items():x[wire.KEYS.index(k)]=v
        return bytearray(struct.pack("<42I8I",*x,100,500,1,0,300,500,0,200))
    def parse(self,b,mode=2):
        with tempfile.TemporaryDirectory() as d:
            p=pathlib.Path(d)/'receipt.bin';p.write_bytes(b);return wire.read(p,mode)
    def test_exact(self):self.assertEqual(self.parse(self.make())['max_hold_ms'],200)
    def test_guards(self):
        for k,v in [('n',257),('used',1),('release',401),('decoder_skips',1),('hold_ms',199),('planned_count',2),('vram',7)]:
            b=self.make();struct.pack_into("<I",b,4*wire.KEYS.index(k),v)
            with self.assertRaises(ValueError):self.parse(b)
        for b in [self.make()[:-1],self.make()+b'\0',self.make()[:168]]:
            with self.assertRaises(ValueError):self.parse(b)
        b=self.make();struct.pack_into("<I",b,168+16+12,199)
        with self.assertRaises(ValueError):self.parse(b)
        with self.assertRaises(ValueError):self.parse(self.make(),0)
if __name__=='__main__':unittest.main()
