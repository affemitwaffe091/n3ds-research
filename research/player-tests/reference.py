#!/usr/bin/env python3
"""CRC of visible NV12 pixels in FFmpeg output, matching verification CIA."""
import csv, json, subprocess, sys, zlib
from pathlib import Path
src=Path(sys.argv[1])
info=json.loads(subprocess.check_output(['ffprobe','-v','error','-select_streams','v:0','-show_streams','-of','json',str(src)]))['streams'][0]
w,h=info['width'],info['height']
assert w%2==h%2==0
size=w*h*3//2
p=subprocess.Popen(['ffmpeg','-v','error','-i',str(src),'-map','0:v:0','-an','-sn','-fps_mode','passthrough','-pix_fmt','nv12','-f','rawvideo','-'],stdout=subprocess.PIPE)
writer=csv.writer(sys.stdout,lineterminator='\n')
writer.writerow(['picture','crc32'])
i=0
while True:
    frame=p.stdout.read(size)
    if not frame: break
    if len(frame)!=size: raise ValueError('truncated frame')
    i+=1
    writer.writerow([i,f'{zlib.crc32(frame):08x}'])
if p.wait()!=0: raise RuntimeError('FFmpeg failed')
