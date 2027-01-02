#!/usr/bin/env python3
"""Host validation; neither tests nor this script access the console."""
from pathlib import Path
import subprocess
import tempfile

repo=Path(__file__).resolve().parents[1]
def run(args):
    subprocess.run([str(x) for x in args],check=True,cwd=repo)
run(['python3',repo/'native/leonida/tests/test_layout.py'])
run(['python3',repo/'native/leonida/tests/test_menu_startup.py'])
run(['python3',repo/'native/leonida/tests/test_menu_framework.py'])
run(['python3',repo/'native/leonida/tests/test_host_io.py'])
run(['python3',repo/'toolchain/test-reduced.py'])
with tempfile.TemporaryDirectory(prefix='vicefx-native-tests-') as td:
    for name in ('budget','budget_transaction'):
        output=Path(td)/name
        run(['clang','-std=c11','-O1','-g','-fsanitize=address,undefined','-fno-sanitize-recover=all',
             repo/('native/leonida/tests/test_'+name+'.c'),'-o',output])
        run([output])
if (repo/'.git').exists():
    run(['git','-c','core.whitespace=cr-at-eol','diff','--check'])
else:
    print('Source archive: Git diff check unavailable (host checks completed).')
