#!/usr/bin/env python3
"""Offline integration checks; this script never contacts a console."""
from pathlib import Path
import subprocess
import sys
import tempfile

repo=Path(__file__).resolve().parents[1]
qs=repo/'native/viqssr'
def run(args,**kw):
    subprocess.run([str(x) for x in args],check=True,**kw)
for name in ('test_combined_host.py','test_combined_menu.py'):
    run([sys.executable,'-B',qs/'tests'/name])
with tempfile.TemporaryDirectory(prefix='combined-publisher-test-') as td:
    out=Path(td)/'host'
    run(['clang','-std=c11','-O1','-g','-DG6_COMBINED_UI=1','-fsanitize=address,undefined',
         '-fno-sanitize-recover=all','-Wall','-Wextra','-Werror','-Wno-unused-function',
         '-I',qs/'src','-I',qs/'src/game/01.002.001','-I',qs/'src/obj/01.002.001',
         qs/'tests/test_host.c','-o',out])
    run([out],cwd=qs)
run([sys.executable,'-B',repo/'toolchain/test-native.py'])
# Includes execution of the retained renderer/Settings machine code in Unicorn.
# Use a Python environment with Unicorn installed, as documented in the build.
run([sys.executable,'-B',qs/'test.py','--version','01.002.001'])
print('Combined controller, native menu, composed pool publisher and retained renderer checks passed.')
