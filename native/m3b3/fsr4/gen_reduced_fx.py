#!/usr/bin/env python3
"""Build ViceFX's postprocessing shaders without any neural upscaler models."""
from pathlib import Path
import struct
import subprocess
import tempfile

root = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory(prefix='vicefx-reduced-fx-') as tmp:
    lines = ['/* Generated ViceFX postprocessing only; no neural model data. */', '#pragma once',
             '#if !G6_REDUCED', '#error "postprocessing-only data requires G6_REDUCED=1"', '#endif',
             '#define F4_NVAR 0', '#define F4_NW 0', '#define F4_MAXK 0', '#define F4_STU_NATIVE 0',
             '#define F4_TEACHER_NATIVE_N 0', '#define F4_TEACHER_ULTRA_4U 0',
             '#define F4_WEIGHTS "none (reduced)"', '#define F4_TEACHER "none (reduced)"',
             'static const f4_blob f4_w_tab[1] = {};', 'static const f4_variant f4_var_tab[1] = {};']
    for name in ('exp', 'rcas', 'hist', 'grain', 'hal', 'pass', 'dofa', 'dofp', 'dofg', 'dofz'):
        spv = Path(tmp) / (name + '.spv')
        subprocess.run(['glslangValidator', '-V', '--target-env', 'vulkan1.1',
                        '-o', str(spv), str(root / ('f4_' + name + '.comp'))], check=True)
        subprocess.run(['spirv-val', '--target-env', 'vulkan1.1', str(spv)], check=True)
        data = spv.read_bytes()
        words = struct.unpack('<%dI' % (len(data)//4), data)
        lines.append('static const uint32_t f4_spv_%s[%d] = {' % (name, len(words)))
        lines.extend('    ' + ','.join('0x%08xu' % w for w in words[i:i+12]) + ','
                     for i in range(0, len(words), 12))
        lines.append('};')
    (root / 'fsr4_f4_data.h').write_text('\n'.join(lines) + '\n')
print('Postprocessing shaders built and validated; zero neural upscaler variants or weights.')
