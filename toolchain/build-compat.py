#!/usr/bin/env python3
"""Rebuild the compatibility host with the exact tested v0.1.0 ViceFX module.

No PS5SX2/module SDK or lighting extraction is needed. The retained module
supports 01.002.001; the 01.003.001 core uses QSSR alone.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
from native_compat import artifact_name, game_data_0103, loader_sdk

ROOT=Path(__file__).resolve().parents[1]
RELEASE_SHA='43191c79a7f2e489e054cb67b5f74a023fa0ae29167d7f22ae86f7e7605932c3'


def run(args,**kw):
    return subprocess.run([str(x) for x in args],check=True,**kw)


def symbols(path):
    output=subprocess.check_output(['llvm-nm','--defined-only',str(path)],text=True)
    return {line.split()[2]:int(line.split()[0],16) for line in output.splitlines() if len(line.split())==3}


def embedded_module(path):
    data=path.read_bytes();names=symbols(path)
    start,end=names['_binary_vk_bin_start'],names['_binary_vk_bin_end']
    phoff=struct.unpack_from('<Q',data,32)[0]
    phsize,count=struct.unpack_from('<HH',data,54)
    for i in range(count):
        kind,flags,offset,va,pa,size,mem,align=struct.unpack_from('<IIQQQQQQ',data,phoff+i*phsize)
        if kind==1 and va<=start<end<=va+size and offset+size<=len(data):
            return data[offset+start-va:offset+end-va]
    raise ValueError('Embedded ViceFX module is not a file-backed ELF segment')


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--original',type=Path,required=True,help='original QSSR-ViceFX-v0.1.0.elf')
    p.add_argument('--loader-sdk',type=Path,required=True)
    args=p.parse_args()
    if hashlib.sha256(args.original.read_bytes()).hexdigest()!=RELEASE_SHA:
        p.error('--original must be the unchanged, tested v0.1.0 combined payload')
    if game_data_0103(ROOT/'native/one'):
        p.error('Use build-native.py to rebuild the backend when adding 01.003.001 ViceFX tables.')
    sdk=loader_sdk(ROOT/'toolchain',args.loader_sdk)
    module=embedded_module(args.original)
    if module[:4]!=b'\x7fELF' or struct.unpack_from('<H',module,16)[0]!=0xfe18:
        p.error('Original payload does not contain a native PS5 module')
    with tempfile.TemporaryDirectory(prefix='qssr-vicefx-compat-build-') as td:
        temp=Path(td);source=temp/'source';stage=temp/'stage';stage.mkdir();source.mkdir()
        for name in ('native','third_party'):
            shutil.copytree(ROOT/name,source/name,ignore=shutil.ignore_patterns('*.elf','*.o','vk.bin','__pycache__'))
        for path in (source/'native').rglob('*'):
            if path.suffix in ('.py','.sh'):
                path.write_text(path.read_text().replace('/tmp/',str(stage)+'/').replace('HERE="/tmp"','HERE="'+str(stage)+'"'))
        env=os.environ.copy()
        env.update(PS5_PAYLOAD_SDK=str(sdk),LLVM_BIN=str(Path(shutil.which('clang')).parent),
                   G6_COMBINED_UI='1',G6_COMBINED_LABEL='combined-r3',G6_NATIVE_UI='1',G6_REDUCED='1',
                   G6_MULTIGEN='1',G6_INLINE='1',G6_MVFG='1',G6_FSR4_F4='1',G6_FSR4_FG='1',
                   G6_FSR4_LSFG='0',NODLL='1',VARIANT='120')
        m3=source/'native/m3b3';(m3/'vk.bin').write_bytes(module)
        run(['ld.lld','-m','elf_x86_64','-r','-b','binary','-o','vk_blob.o','vk.bin'],cwd=m3)
        run(['bash',source/'native/m3b2/build-blobs.sh'],env=env)
        run(['bash',source/'native/one/build.sh'],env=env)
        built=source/'native/one/ps5-fg.elf';image=built.read_bytes();names=symbols(built)
        assert embedded_module(built)==module,'Retained backend changed'
        for name in ('main','core_01002001','core_01003001','vfx_host_io_start','vfx_combined_publish'):
            assert name in names,name
        for marker in (b'PPSA38500',b'PPSA01547',b'PPSA29660',b'QSSR-only mode',b'combined-r3 ready.',
                       b'payload SDK process access verified',b'VICEFX TRAINER'):
            assert marker in image,marker
        assert b'This combined build targets firmware 13.60' not in image
        assert b'This program cannot be run in DOS mode' not in image
        out=ROOT/'dist';out.mkdir(exist_ok=True)
        output=out/artifact_name(True,'r3');shutil.copy2(built,output)
        manifest={'payload':output.name,'sha256':hashlib.sha256(image).hexdigest(),'bytes':len(image),
                  'original_payload_sha256':RELEASE_SHA,'retained_module_sha256':hashlib.sha256(module).hexdigest(),
                  'retained_module_unchanged':True,'qssr_versions':['01.002.001','01.003.001'],
                  'vicefx_versions':['01.002.001'],'candidate_title_ids':['PPSA38500','PPSA01547','PPSA29660'],
                  'game_signature_checks_required':True,'firmware_policy':'linked SDK initialization and process access',
                  'sdk_crt_sha256':hashlib.sha256((sdk/'target/lib/crt1.o').read_bytes()).hexdigest(),
                  'sdk_libc_sha256':hashlib.sha256((sdk/'target/lib/libc.a').read_bytes()).hexdigest(),
                  'console_tested':False}
        (out/'combined-r3-build.json').write_text(json.dumps(manifest,indent=2)+'\n')
        print(output,manifest['sha256'])


if __name__=='__main__':main()
