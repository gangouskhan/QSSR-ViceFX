#!/usr/bin/env python3
"""Inspect the compiled native artifacts. Prints a small JSON audit report."""
from pathlib import Path
import argparse
import hashlib
import json
import os
import re
import struct
import subprocess
from native_compat import artifact_name

repo=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser()
parser.add_argument('--combined',action='store_true')
parser.add_argument('--revision',choices=['r1','r2','r3','r4','r5'],default='r5')
parser.add_argument('--full-0103',action='store_true',help='require rebuilt ViceFX support for both game versions')
args=parser.parse_args()
dist=repo/'dist'
module=dist/'native-module.elf'
symbols=dist/'native-module-symbols.elf'
payload=dist/artifact_name(args.combined, args.revision)
def output(args):
    # All required symbols are local; keep offline auditing off debuginfod.
    return subprocess.check_output([str(x) for x in args],text=True,
                                   env={**os.environ,'DEBUGINFOD_URLS':''})
def headers(path):
    data=path.read_bytes()
    assert data[:7]==b'\x7fELF\x02\x01\x01'
    fields=struct.unpack_from('<HHIQQQIHHHHHH',data,16)
    phoff,phsize,count=fields[4],fields[8],fields[9]
    return data,[struct.unpack_from('<IIQQQQQQ',data,phoff+i*phsize) for i in range(count)]
data,ph=headers(module)
assert struct.unpack_from('<H',data,16)[0]==0xfe18
span=(max(p[3]+p[6] for p in ph if p[0]==1)+0x3fff)&~0x3fff
assert span<=0x2000000
nm=output(['llvm-nm','--defined-only',symbols])
assert 'g_runtime_game_base' in nm and 'g_native_controls' in nm
assert any(line.endswith(' T putchar') or line.endswith(' t putchar') for line in nm.splitlines())
assert 'menu_pad_hook' not in nm and 'menu_thread' not in nm
undefined=output(['llvm-nm','--undefined-only',symbols])
assert not any(line.split()[-1]=='putchar' for line in undefined.splitlines() if line.split())
ctor=output(['llvm-objdump','--disassemble-symbols=_GLOBAL__sub_I_lsfg_test.cpp',symbols])
assert 'g_runtime_game_base' in ctor and '0xa3ed988(%rax)' in ctor
assert '0xa7ed988' not in ctor
host_nm=output(['llvm-nm','--defined-only',payload])
for name in ('main','vicefx_native_session','vfx_native_find_game','vfx_native_backend_result'):
    assert any(line.endswith(' T '+name) for line in host_nm.splitlines()),name
host,host_ph=headers(payload)
assert b'Native menu: Leonida registration path installed' in host
if args.combined:
    for name in ('vfx_combined_accept','vfx_combined_publish','vfx_combined_hooks_ready','vfx_combined_wait_menu','vfx_combined_menu_finished'):
        assert any(line.endswith(' T '+name) for line in host_nm.splitlines()),name
    assert 'settings_host' not in host_nm,'old second menu controller must not be linked'
    for marker in (b'QSSR+ViceFX: ',('combined-'+args.revision+' ready.').encode(),b'VICEFX TRAINER',b'one Settings table',
                   b'no second reservation',b'/data/VI-QSSR/libScePsmlMfsr2b.prx',
                   b'/data/QSSR/libScePsmlMfsr2b.prx',b'/data/VI-QSSR/sdk/libScePsmlMfsr2b.prx'):
        assert marker in host,marker
    assert b'Waiting for Leonida' not in host
    if args.revision=='r1':
        assert hashlib.sha256(data).hexdigest()=='79098b11fc5ced6546ba7750919f17e10493709df5a0f936df837d33706d2c42'
    else:
        assert b'native Settings: %s %u %s' in data
        assert b'Queued until gameplay resumes.' in data
        assert b'Trainer: %s; Settings paused' in host
else:
    assert b'ViceFX Native: ' in host and b'r4 loaded. Settings' in host
guarded=re.findall(r'^VFX_HOST_IO\([^,]+,([A-Za-z_][A-Za-z0-9_]*)',
                   (repo/'native/leonida/host_io_api.inc').read_text(),re.M)
for name in guarded:
    assert any(line.endswith(' T __wrap_'+name) for line in host_nm.splitlines()),name
assert any(line.endswith(' T vfx_host_io_start') for line in host_nm.splitlines())
main_code=output(['llvm-objdump','--disassemble-symbols=main',payload])
assert '<vfx_host_io_start>' in main_code
copyout_code=output(['llvm-objdump','--disassemble-symbols=__wrap_kernel_copyout',payload])
# On a disabled guard, the compiled initial zero branch goes directly to a
# tail jump into the real SDK. It never reaches pthread or __error calls.
match=re.search(r'\bje\s+0x([0-9a-f]+)\s+<__wrap_kernel_copyout',copyout_code)
assert match,copyout_code
assert re.search(r'^\s*'+match[1]+r':.*\bjmp\s+0x[0-9a-f]+\s+<kernel_copyout>',copyout_code,re.M)
provenance=json.loads((repo/'native/leonida/framework-provenance.json').read_text())
tab_hash=hashlib.sha256((repo/'native/leonida/tab_base.h').read_bytes()).hexdigest()
assert tab_hash==provenance['tab_base_sha256']
assert b'This program cannot be run in DOS mode' not in host
assert data in host,'payload must embed the audited native module unchanged'
if args.full_0103:
    assert args.combined
    assert 'GB_0103_MAP' in host_nm and 'GB_0103_MAP' in nm
    assert 'GP_PATCHES_0103' in host_nm
    assert b'QSSR-only mode; ViceFX backend tables are unavailable' not in host
    for was,now in ((0xe7c5700,0xe6e3100),(0xe7c5800,0xe6e2d40)):
        pair=struct.pack('<II',was,now)
        assert pair in data and pair in host,'combined scratch map missing'
    if args.revision in ('r4','r5'):
        assert struct.pack('<II',0xadb71ac,0xad0e3dc) in data,'Trainer pause flag mapping missing'
    manifest=json.loads((dist/('combined-'+args.revision+'-build.json')).read_text())
    assert manifest['sha256']==hashlib.sha256(host).hexdigest()
    assert manifest['module_sha256']==hashlib.sha256(data).hexdigest()
    assert manifest['vicefx_versions']==manifest['qssr_versions']==['01.002.001','01.003.001']
    for header,digest in manifest['game_data_sha256'].items():
        assert hashlib.sha256((repo/'native/one'/header).read_bytes()).hexdigest()==digest
report={
    'result':'pass',
    'revision':'combined-'+args.revision if args.combined else 'native-with-bootstrap-fix',
    'artifacts':{p.name:{'bytes':p.stat().st_size,'sha256':hashlib.sha256(p.read_bytes()).hexdigest()}
                 for p in (payload,module,symbols)},
    'module_span':hex(span),'module_region':hex(0x2000000),
    'module_spare_bytes':0x2000000-span,
    'runtime_base_constructor':True,'local_putchar':True,
    'native_controls_compiled':True,'overlay_pad_hook_absent':True,'overlay_thread_absent':True,
    'native_host_entrypoints_linked':True,'embedded_module_exact_match':True,
    'leonida_registration_path_linked':True,'leonida_tab_helper_sha256':tab_hash,
    'host_sdk_io_guarded_entries':len(guarded),'host_io_init_called_from_main':True,
    'compiled_bootstrap_direct_sdk_return':True,'single_qssr_menu_owner':args.combined,
    'trainer_pause_queue':args.combined and args.revision in ('r2','r3','r4','r5'),
    'windows_pe_message_absent':True,
    'console_tested':False,
    'full_0103_backend_checked':args.full_0103,
}
print(json.dumps(report,indent=2))
