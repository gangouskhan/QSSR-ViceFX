#!/usr/bin/env python3
from pathlib import Path
import subprocess
import tempfile

repo=Path(__file__).resolve().parents[1]
def run(args):
    subprocess.run([str(x) for x in args],check=True,cwd=repo)
with tempfile.TemporaryDirectory(prefix='vicefx-reduced-tests-') as td:
    tmp=Path(td)
    flags=['-std=c++20','-O1','-g','-fsanitize=address,undefined','-fno-sanitize-recover=all']
    run(['clang++',*flags,'-mavx2','-Wno-unused-function','native/m3b3/tests/reduced_test.cpp','-o',tmp/'policy'])
    run([tmp/'policy'])
    run(['clang++',*flags,'-mavx2','-Wno-unused-function','native/m3b3/tests/native_trainer_bridge_test.cpp','-o',tmp/'trainer-bridge'])
    for build in ('0','1'):
        run([tmp/'trainer-bridge',build])
    run(['clang','-O1','-c','native/m3b2/threadblob.c','-o',tmp/'threadblob.o'])
    run(['clang++',*flags,'-Inative/m3b2','native/m3b3/tests/runtime_bootstrap_test.cpp',tmp/'threadblob.o','-o',tmp/'startup'])
    run([tmp/'startup'])
