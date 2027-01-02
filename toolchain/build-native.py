#!/usr/bin/env python3
"""Build native-Settings ViceFX in isolated temporary staging; no console access."""
from pathlib import Path
import argparse
import hashlib
import json
import os
import shutil
import subprocess
import tempfile
from native_compat import artifact_name, game_data_0103, loader_sdk

repo = Path(__file__).resolve().parents[1]
ap = argparse.ArgumentParser()
ap.add_argument('--tools', type=Path, required=True, help='toolchain directory containing sdk285, sdk-current and bin')
ap.add_argument('--loader-sdk', type=Path, help='installed payload SDK; overrides automatic SDK directory selection')
ap.add_argument('--game-data-0103', type=Path, help='local directory with verified 01.003.001 address, patch and lighting headers')
ap.add_argument('--ps5sx2', type=Path, required=True)
ap.add_argument('--vicefx-release', type=Path, required=True, help='your official ViceFX 1.1.2 ELF (local lighting input)')
ap.add_argument('--reuse-module',type=Path,help='retain an already built ViceFX backend byte for byte')
ap.add_argument('--reuse-module-symbols',type=Path,help='matching symbols for the retained backend')
ap.add_argument('--combined',action='store_true',help='use QSSR as the single launcher and native-menu owner')
ap.add_argument('--revision',choices=['r1','r2','r3','r4','r5'],default='r5',help='combined artifact label')
args = ap.parse_args()
if bool(args.reuse_module)!=bool(args.reuse_module_symbols):
    ap.error('--reuse-module and --reuse-module-symbols must be supplied together')
try:
    selected_sdk = loader_sdk(args.tools, args.loader_sdk)
    game_headers = game_data_0103(args.game_data_0103 or repo/'native/one', required=True)
except ValueError as error:
    ap.error(str(error))
if game_headers and args.reuse_module:
    ap.error('01.003.001 requires rebuilding the backend with the same game data; --reuse-module is not allowed')
print('Loader SDK:', selected_sdk, flush=True)
print('Combined game builds:', '01.002.001, 01.003.001' if game_headers else '01.002.001 (01.003.001 backend data missing)', flush=True)
def run(cmd, **kw):
    subprocess.run([str(x) for x in cmd], check=True, **kw)

with tempfile.TemporaryDirectory(prefix='vicefx-native-schema-') as td:
    exporter=Path(td)/'export'
    run(['clang++','-std=c++20','-O1','-mavx2','-Wno-unused-function',repo/'native/leonida/export_controls.cpp','-o',exporter])
    with (repo/'native/leonida/controls.json').open('w') as output:
        subprocess.run([str(exporter)],check=True,stdout=output)
    run(['python3','-I',repo/'native/leonida/generate_tabs.py'])

with tempfile.TemporaryDirectory(prefix='vicefx-native-build-') as td:
    tmp = Path(td)
    src, stage = tmp/'source', tmp/'stage'
    stage.mkdir()
    src.mkdir()
    for name in ('native', 'third_party', 'driver'):
        shutil.copytree(repo/name, src/name, ignore=shutil.ignore_patterns('*.elf', 'vk.bin', '__pycache__'))
    for header in game_headers:
        shutil.copy2(header, src/'native/one'/header.name)
    if game_headers:
        run(['bash', src/'native/one/tests/run_game_build_test.sh'])
        run(['bash', src/'native/one/tests/run_game_patches_test.sh'])
        run(['bash', src/'native/m3b3/tests/run_tc_switch_test.sh'])
    # Upstream stages in fixed /tmp names. Each copy here uses its own prefix,
    # so another build or agent can use upstream tooling at the same time.
    for p in (src/'native').rglob('*'):
        if p.suffix in ('.py', '.sh'):
            p.write_text(p.read_text().replace('/tmp/', str(stage)+'/').replace('HERE="/tmp"', 'HERE="'+str(stage)+'"'))
    (tmp/'PS5SX2').symlink_to(args.ps5sx2.resolve(), target_is_directory=True)
    (tmp/'module-sdk').symlink_to((args.tools/'sdk285').resolve(), target_is_directory=True)
    shutil.copytree(selected_sdk, tmp/'loader-sdk', symlinks=True)
    lighting=tmp/'natural.tctg'
    if not args.reuse_module:
        run(['python3', '-I', repo/'toolchain/extract-personal-lighting.py', args.vicefx_release, lighting])
    env=os.environ.copy()
    env.update(PS5_PAYLOAD_SDK=str(tmp/'module-sdk'), PS5_CLANG=shutil.which('clang'),
               LLD=shutil.which('ld.lld'), OBJCOPY=shutil.which('llvm-objcopy'), AR=shutil.which('llvm-ar'),
               LLVM_BIN=str(Path(shutil.which('clang')).parent), TOOL=str((args.tools/'bin/ps5-native-tool').resolve()),
               NAT=str(tmp/'PS5SX2/ps5/proto/native'), HERE_ORBIS=str(tmp/'PS5SX2/ps5/coreorbis'),
               VULKAN_INC=str(tmp/'PS5SX2/3rdparty/vulkan/include'), VK=str(src/'driver/prebuilt'),
               LLD_EXTRA='-z nodynamic-undefined-weak', TC_TABLE=str(lighting),
               G6_MULTIGEN='1', G6_INLINE='1', G6_MVFG='1', G6_FSR4_F4='1', G6_FSR4_FG='1',
               G6_FSR4_LSFG='0', G6_REDUCED='1', G6_NATIVE_UI='1', NODLL='1', VARIANT='120')
    if args.combined:env.update(G6_COMBINED_UI='1',G6_COMBINED_LABEL='combined-'+args.revision)
    m3=src/'native/m3b3'
    run(['bash', src/'native/m3b2/build-blobs.sh'], env=env)
    if args.reuse_module:
        module=tmp/'retained-native-module.elf'
        module_symbols=tmp/'retained-native-module-symbols.elf'
        shutil.copy2(args.reuse_module,module)
        shutil.copy2(args.reuse_module_symbols,module_symbols)
        data=module.read_bytes()
        if data[:7]!=b'\x7fELF\x02\x01\x01' or int.from_bytes(data[16:18],'little')!=0xfe18:
            raise SystemExit('Retained backend is not a native PS5 module')
        print('Retaining ViceFX backend byte for byte:',hashlib.sha256(data).hexdigest(),flush=True)
    else:
        run(['python3', '-I', m3/'fsr4/gen_reduced_fx.py'], env=env)
        run(['bash', m3/'setup.sh'], env=env)
        run(['bash', m3/'build-lsfg.sh'], env=env)
        module=stage/'g6mod/lsfg/mod-native.elf'
        module_symbols=stage/'g6mod/lsfg/llvm-pie.elf'
    shutil.copy2(module, m3/'vk.bin')
    run([env['LLD'], '-m','elf_x86_64','-r','-b','binary','-o','vk_blob.o','vk.bin'], cwd=m3, env=env)
    env['PS5_PAYLOAD_SDK']=str(tmp/'loader-sdk')
    run(['bash', src/'native/one/build.sh'], env=env)
    out=repo/'dist'
    out.mkdir(exist_ok=True)
    dest=out/artifact_name(args.combined, args.revision)
    shutil.copy2(src/'native/one/ps5-fg.elf', dest)
    shutil.copy2(module_symbols, out/'native-module-symbols.elf')
    shutil.copy2(module, out/'native-module.elf')
    def sha(path):
        return hashlib.sha256(path.read_bytes()).hexdigest()
    manifest = {
        'payload':dest.name, 'sha256':sha(dest), 'bytes':dest.stat().st_size,
        'build_method':'full source rebuild', 'module_sha256':sha(out/'native-module.elf'),
        'qssr_versions':['01.002.001','01.003.001'] if args.combined else [],
        'vicefx_versions':['01.002.001','01.003.001'],
        'candidate_title_ids':['PPSA38500','PPSA01547','PPSA29660'],
        'game_signature_checks_required':True,
        'firmware_policy':'linked SDK initialization and process access; no numeric firmware cutoff',
        'sdk_crt_sha256':sha(selected_sdk/'target/lib/crt1.o'),
        'sdk_libc_sha256':sha(selected_sdk/'target/lib/libc.a'),
        'game_data_sha256':{h.name:sha(h) for h in game_headers},
        'console_tested':False,
    }
    provenance = selected_sdk/'qssr-sdk.json'
    if provenance.is_file():
        manifest['sdk_provenance'] = json.loads(provenance.read_text())
    label = 'combined-'+args.revision if args.combined else 'native'
    (out/(label+'-build.json')).write_text(json.dumps(manifest,indent=2)+'\n')
    print(dest, hashlib.sha256(dest.read_bytes()).hexdigest())
