from pathlib import Path
import os
import subprocess, tempfile, shutil
root = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as d:
    p = Path(d)
    shutil.copytree(root / 'fixtures', p / 'fixtures')
    (p / 'build').mkdir()
    common = [str(root/'src'/f'g1_{name}.c') for name in ('idr','config','driver','service')]
    tests = [
      ('arena', ['buffer-arena/arena.c','buffer-arena/test.c'], False),
      ('wire', ['os034-service-adapter/adapter.c','os034-service-adapter/test.c'], True),
      ('owner', ['os036-owner-backend/owner.c','os036-owner-backend/test.c'], True),
      ('mvc-prep', ['lab-integration/preparation/base_config.c','lab-integration/preparation/candidate.c','lab-integration/preparation/test_candidate.c'], False),
      ('completion-compile', ['lab-integration/service/lab_completion.c'], False),
    ]
    for name, sources, use_common in tests:
        args = [os.environ.get('CC', 'cc'),'-std=c11','-O2','-Wall','-Wextra','-Werror','-pthread','-I'+str(root/'include')]
        args += common if use_common else []
        args += [str(root/s) for s in sources]
        if name == 'completion-compile':
            subprocess.run(args + ['-c','-o',str(p/'completion.o')], check=True)
        else:
            subprocess.run(args + ['-o',str(p/name)], check=True)
            subprocess.run([str(p/name)],cwd=p,check=True)
    evidence = root.parent / "evidence-format"
    protocol = root.parent / "host-protocol"
    for name, inputs in [
        ("evidence", [evidence/"evidence.c", evidence/"test_evidence.c"]),
        ("protocol", [protocol/"test_protocol.c"]),
    ]:
        subprocess.run([os.environ.get("CC", "cc"),"-std=c11","-O2","-Wall","-Wextra","-Werror", *map(str, inputs), "-o", str(p/name)], check=True)
        subprocess.run([str(p/name)], cwd=p, check=True)
