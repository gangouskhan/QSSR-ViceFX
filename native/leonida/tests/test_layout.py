#!/usr/bin/env python3
"""Check the generated native menu and run VI.QSSR's real pure matcher."""
from pathlib import Path
import json
import re
import struct
import subprocess
import tempfile

root=Path(__file__).resolve().parents[1]
expected=json.loads((root/'tests/qssr_340_abi.json').read_text())
controls=json.loads((root/'controls.json').read_text())
assert len(controls)==37
assert {c['tab'] for c in controls}=={0,1}
assert 'World' not in {c['section'] for c in controls}
assert {'Heal','Never wanted'}<=set(c['label'] for c in controls)
for label in ('UI mask','Character guard'):
    c=next(c for c in controls if c['label']==label)
    assert c['max']==1 and 'Values: 0 OFF; 1 ON;' in c['help'] and 'SHOW' not in c['help']
assert all(c['max']>=1 and c['max']<1000 for c in controls)
assert not any(any(word in c['label'].lower() for word in ('leonida','gore','film','resolution','upscaler')) for c in controls)

def menu(version):
    text=(root/'generated'/version/'vfx_tab.h').read_text()
    memory={};lines=[]
    for a,n,old,new in re.findall(r'\{(0x[0-9a-fA-F]+)u,(\d+),"([0-9a-f]*)","([0-9a-f]*)"',text):
        a,n=int(a,16),int(n);b=bytes.fromhex(new)
        assert len(b)==n
        memory.update((a+i,x) for i,x in enumerate(b));lines.append((a,n))
    def read(a,n):return bytes(memory.get(a+i,0) for i in range(n))
    def q(a):return struct.unpack('<Q',read(a,8))[0]
    def phrase(k):
        labels=0xe806400;n=q(labels)
        for i in range(n):
            key,obj=struct.unpack('<QQ',read(labels+8+16*i,16))
            if key==k:
                at=q(obj-0x400000+8)-0x400000
                return read(at,512).split(b'\0')[0].decode()
        raise AssertionError(k)
    e=expected[version]
    rows=[q(0xe805c00+8*i)-0x400000 for i in range(69)]
    assert rows==e['rows'] and q(0xe805c00+8*69)==0
    assert q(0xe806400)==194
    keys=[q(0xe806400+8+16*i) for i in range(194)]
    assert keys==e['keys']
    pages=[]
    for tab,title in enumerate(('VICEFX','VICEFX TRAINER')):
        header=struct.unpack('<12I',read(0xe80f000+48*tab,48));pages.append(header[6])
        assert phrase(header[8])==title
    for i,obj in enumerate(rows):
        record=q(obj+96)-0x400000
        t=struct.unpack('<20I',read(record,80))
        if i<len(controls):
            c=controls[i]
            assert t[0]==t[1]==pages[c['tab']]
            assert phrase(t[4])==c['label']
            assert t[11]==t[14]==c['max']
            assert q(obj+16)==0x400000+0xe830000+24+4*i
        else:assert t[0]==t[1]==0
    # Nothing of the native menu may overwrite the relocated ViceFX structures.
    ours={
        '01.002.001':((0xe7c5700,0xd8),(0xe7c5800,0x268),(0xe7c6000,0xb00),
                       (0xe7c6b00,0x110),(0xe7c6c40,0x100),(0xe7c7bf0,0x210),(0xe7c7ff8,8)),
        '01.003.001':((0xe6e3100,0xd8),(0xe6e2d40,0x268),(0xe6e2000,0xb00),
                       (0xe6e2b00,0x110),(0xe6e2c40,0x100),(0xe6e3bf0,0x210),(0xe6e3ff8,8)),
    }[version]
    shared=(root/'game'/version/'shared.h').read_text()
    current_bss=int(re.search(r'#define BSS_TAIL_LO\s+(0x[0-9a-fA-F]+)',shared)[1],16)
    for i,(start,size) in enumerate(ours):
        assert start>=current_bss
        for other,length in ours[i+1:]:
            assert start+size<=other or other+length<=start,(version,hex(start),hex(other))
        for a,n in lines:
            assert a+n<=start or start+size<=a,(version,hex(a),hex(start))
    # The generated records must also leave standalone QSSR's own menu area clear.
    for a,n in lines:assert a+n<=0xe826000 or a>=0xe828000
    print(version,': 37 visible ViceFX controls, 32 inactive ABI records, QSSR ABI preserved; shared memory clear')
    return rows,keys

def c_array(name,values,kind='uint32_t'):
    return 'static const '+kind+' '+name+'[]={'+','.join(hex(v) for v in values)+'};\n'
with tempfile.TemporaryDirectory(prefix='vicefx-qssr-abi-test-') as td:
    tmp=Path(td)
    for version in expected:
        rows,keys=menu(version);e=expected[version]
        code='''#include <assert.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#define COUNT(a) (sizeof(a)/sizeof *(a))
struct le_menu {const char *release;const uint32_t *rows,*keys;uint16_t row_count,key_count;uint8_t hide[3];};
struct entry {uint64_t key,object;};
static uint64_t g_base=0x5305c000;
'''
        code+=c_array('expected_rows',e['rows'])+c_array('expected_keys',e['keys'])
        code+='static const struct le_menu le_menus[]={{"3.4.0",expected_rows,expected_keys,69,194,{24,25,50}}};\n'
        code+=(root/'tests/qssr_match.inc').read_text()
        code+=c_array('actual_rows',rows)+c_array('actual_keys',keys)
        code+='''int main(void) {
    uint64_t rows[70]={0};struct entry labels[194]={0};
    for(unsigned i=0;i<69;i++)rows[i]=g_base+actual_rows[i];
    for(unsigned i=0;i<194;i++)labels[i].key=actual_keys[i];
    assert(le_find(194,labels,rows)==&le_menus[0]);
    labels[17].key^=1;assert(!le_find(194,labels,rows));labels[17].key^=1;
    rows[12]+=8;assert(!le_find(194,labels,rows));
    puts("Actual VI.QSSR menu matcher accepts the ViceFX native layout and rejects altered rows/keys.");
}'''
        source=tmp/(version+'.c');binary=tmp/version;source.write_text(code)
        subprocess.run(['clang','-std=c11','-O1','-g','-fsanitize=address,undefined','-fno-sanitize-recover=all',source,'-o',binary],check=True)
        subprocess.run([binary],check=True)
