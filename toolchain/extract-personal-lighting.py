#!/usr/bin/env python3
"""Recover the unchanged lighting table from the user's pinned ViceFX release.

The table is a local build input; it is never written into the source tree.
"""
import hashlib
from pathlib import Path
import struct
import sys

data = Path(sys.argv[1]).read_bytes()
expected = 'cf5eff9bae0304ed0cdcc5754f220e74360007a3027e7c26048a41e4bbafe461'
if hashlib.sha256(data).hexdigest() != expected:
    sys.exit('Lighting extraction requires the pinned official ViceFX 1.1.2 binary.')
entries_at, cycles_at, vars_at, count = 0x15f8980, 0x161b340, 0x161b3b0, 17720
cycles = struct.unpack_from('<27I', data, cycles_at)
vars = dict(struct.unpack_from('<H2xI', data, vars_at+i*8) for i in range(41))
assert len(vars) == 41 and len(set(cycles)) == 27
assert b'NH9iG-vi11\0' in data and b'WINDY NATURAL 1.0\0' in data
out = bytearray(struct.pack('<4sIII32s', b'TCTG', 1, count, 0, b'NH9iG-vi11'))
keys = set()
for i in range(count):
    v, c, rs, mod, game = struct.unpack_from('<HBBHH', data, entries_at+i*8)
    r, s = rs>>4, rs&15
    assert v in vars and c < 27 and r < 2 and s < 13 and mod != game
    key = (v, c, r, s)
    assert key not in keys
    keys.add(key)
    out += struct.pack('<IIHBBHH', cycles[c], vars[v], v, r, s, mod, game)
Path(sys.argv[2]).write_bytes(out)
print('Lighting: 17,720 unchanged values, 27 cycles, 41 verified variable hashes.')
