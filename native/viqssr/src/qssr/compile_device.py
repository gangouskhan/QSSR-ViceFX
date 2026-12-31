"""Build a freestanding device object in the target PS5 version work directory."""
from pathlib import Path
import os
import struct
import subprocess

obj_root = Path(__file__).resolve().parents[1]/'obj'


def compile_device(name, code, limit, source_dir, work, game_dir, optimization='-O2', *flags):
    subprocess.run([os.environ.get('QSSR_CLANG','clang'),'-target','x86_64-unknown-none-elf',optimization,*flags,'-Wall','-Wextra','-Werror',
                    '-ffreestanding','-fpie','-fvisibility=hidden','-mno-red-zone','-fno-builtin',
                    '-fno-stack-protector','-fno-asynchronous-unwind-tables','-fno-jump-tables',
                    '-mno-sse','-mno-avx','-I',game_dir,'-I',work,'-c',source_dir/f'{name}_device.c','-o',f'{name}.o'], cwd=work, check=True)
    subprocess.run([os.environ.get('QSSR_LD','ld.lld.exe' if os.name=='nt' else 'ld.lld'),'-m','elf_x86_64','-T',f'{name}.ld','-o',f'{name}.elf',f'{name}.o'], cwd=work, check=True)
    elf = (work/f'{name}.elf').read_bytes()
    entry, _, sh = struct.unpack_from('<QQQ', elf, 24)
    stride, count = struct.unpack_from('<HH',elf,58)
    sections = [struct.unpack_from('<IIQQQQIIQQ',elf,sh+i*stride) for i in range(count)]
    def data(sec):
        return elf[sec[4]:sec[4]+sec[5]]
    section, = [s for s in sections if s[2]&2 and s[5]]
    blob = data(section)
    if entry!=code or section[2]!=6 or section[3]!=code or code+len(blob)>limit:
        raise ValueError('unexpected device code placement')
    symtab, = [s for s in sections if s[1]==2]
    names = data(sections[symtab[6]])
    symbols = {names[n:names.index(0,n)].decode():v
               for n,_,_,_,v,_ in struct.iter_unpack('<IBBHQQ',data(symtab))}
    return blob, symbols
