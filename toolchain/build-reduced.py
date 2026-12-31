#!/usr/bin/env python3
"""Build reduced ViceFX in isolated temporary staging; no console access."""
from pathlib import Path
import argparse
import hashlib
import os
import shutil
import subprocess
import tempfile

repo = Path(__file__).resolve().parents[1]
ap = argparse.ArgumentParser()
ap.add_argument('--tools', type=Path, required=True, help='toolchain directory containing sdk285, sdk-fw1360-1442, bin')
ap.add_argument('--ps5sx2', type=Path, required=True)
ap.add_argument('--vicefx-release', type=Path, required=True, help='your official ViceFX 1.1.2 ELF (local lighting input)')
args = ap.parse_args()
def run(cmd, **kw):
    subprocess.run([str(x) for x in cmd], check=True, **kw)

with tempfile.TemporaryDirectory(prefix='vicefx-reduced-build-') as td:
    tmp = Path(td)
    src, stage = tmp/'source', tmp/'stage'
    stage.mkdir()
    src.mkdir()
    for name in ('native', 'third_party', 'driver'):
        shutil.copytree(repo/name, src/name, ignore=shutil.ignore_patterns('*.elf', 'vk.bin', '__pycache__'))
    # Upstream stages in fixed /tmp names. Each copy here uses its own prefix,
    # so another build or agent can use upstream tooling at the same time.
    for p in (src/'native').rglob('*'):
        if p.suffix in ('.py', '.sh'):
            p.write_text(p.read_text().replace('/tmp/', str(stage)+'/').replace('HERE="/tmp"', 'HERE="'+str(stage)+'"'))
    (tmp/'PS5SX2').symlink_to(args.ps5sx2.resolve(), target_is_directory=True)
    (tmp/'module-sdk').symlink_to((args.tools/'sdk285').resolve(), target_is_directory=True)
    shutil.copytree(args.tools/'sdk-fw1360-1442', tmp/'loader-sdk')
    lighting=tmp/'natural.tctg'
    run(['python3', '-I', repo/'toolchain/extract-personal-lighting.py', args.vicefx_release, lighting])
    env=os.environ.copy()
    env.update(PS5_PAYLOAD_SDK=str(tmp/'module-sdk'), PS5_CLANG=shutil.which('clang'),
               LLD=shutil.which('ld.lld'), OBJCOPY=shutil.which('llvm-objcopy'), AR=shutil.which('llvm-ar'),
               LLVM_BIN=str(Path(shutil.which('clang')).parent), TOOL=str((args.tools/'bin/ps5-native-tool').resolve()),
               NAT=str(tmp/'PS5SX2/ps5/proto/native'), HERE_ORBIS=str(tmp/'PS5SX2/ps5/coreorbis'),
               VULKAN_INC=str(tmp/'PS5SX2/3rdparty/vulkan/include'), VK=str(src/'driver/prebuilt'),
               LLD_EXTRA='-z nodynamic-undefined-weak', TC_TABLE=str(lighting),
               G6_MULTIGEN='1', G6_INLINE='1', G6_MVFG='1', G6_FSR4_F4='1', G6_FSR4_FG='1',
               G6_FSR4_LSFG='0', G6_REDUCED='1', NODLL='1', VARIANT='120')
    m3=src/'native/m3b3'
    run(['bash', src/'native/m3b2/build-blobs.sh'], env=env)
    run(['python3', '-I', m3/'fsr4/gen_reduced_fx.py'], env=env)
    run(['bash', m3/'setup.sh'], env=env)
    run(['bash', m3/'build-lsfg.sh'], env=env)
    module=stage/'g6mod/lsfg/mod-native.elf'
    shutil.copy2(module, m3/'vk.bin')
    run([env['LLD'], '-m','elf_x86_64','-r','-b','binary','-o','vk_blob.o','vk.bin'], cwd=m3, env=env)
    env['PS5_PAYLOAD_SDK']=str(tmp/'loader-sdk')
    run(['bash', src/'native/one/build.sh'], env=env)
    out=repo/'dist'
    out.mkdir(exist_ok=True)
    dest=out/'ps5-vicefx-reduced-fw1360-1442.elf'
    shutil.copy2(src/'native/one/ps5-fg.elf', dest)
    shutil.copy2(stage/'g6mod/lsfg/llvm-pie.elf', out/'reduced-module-symbols.elf')
    shutil.copy2(module, out/'reduced-module.elf')
    print(dest, hashlib.sha256(dest.read_bytes()).hexdigest())
