from pathlib import Path
import os
import tempfile, shutil, subprocess
root=Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as d:
    p=Path(d)
    (p/'build').mkdir()
    shutil.copytree(root/'fixtures',p/'fixtures')
    for name in ('driver','config','service'):
        files=[root/'src'/f'g1_{x}.c' for x in ('idr','config','driver','service')]
        subprocess.run([os.environ.get('CC', 'cc'),'-std=c11','-O2','-Wall','-Wextra','-Werror','-pthread','-I'+str(root/'include'),*map(str,files),str(root/'tests'/f'test_{name}.c'),'-o',str(p/name)],check=True)
        subprocess.run([str(p/name)],cwd=p,check=True)
