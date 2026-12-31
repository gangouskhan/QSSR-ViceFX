#!/usr/bin/env python3
"""Project only ViceFX controls into the verified Leonida 3.4 menu ABI.

Keep its hooks, 69 row addresses and 194 label keys so standalone VI.QSSR
can use its existing strict compatibility checks. Unused records have page 0.
No Leonida feature handlers or configuration are built.
"""
from pathlib import Path
import json
import re
import struct

ROOT=Path(__file__).resolve().parent
BASE=0x400000
LABELS,ROWS,TABS=0xe806400,0xe805c00,0xe80f000
CHANNEL=0xe830000
controls=json.loads((ROOT/'controls.json').read_text())
assert len(controls)<=69

def build(version):
    text=(ROOT/'game'/version/'data_tab.h').read_text()
    body=text.split('g_names[]')[1].split('\n};')[0]
    lines=[];mem={}
    for a,n,old,new in re.findall(r'\{(0x[0-9a-fA-F]+),\s*(\d+),\s*"([0-9a-f]*)",\s*"([0-9a-f]*)"',body):
        a,n=int(a,16),int(n);old,new=bytes.fromhex(old),bytes.fromhex(new)
        assert len(old)==len(new)==n
        lines.append((a,n,old));mem.update((a+i,b) for i,b in enumerate(new))
    def read(a,n):return bytes(mem.get(a+i,0) for i in range(n))
    def write(a,b):mem.update((a+i,x) for i,x in enumerate(b))
    def q(a):return struct.unpack('<Q',read(a,8))[0]
    def putq(a,v):write(a,struct.pack('<Q',v))
    n=q(LABELS)
    assert n==194
    keys=[q(LABELS+8+i*16) for i in range(n)]
    assert len(set(keys))==n
    objects=LABELS+8+n*16
    vt=objects+n*16
    # First post-label row object marks the end of the original text arena.
    limit=min(a for a,size,_ in lines if a>LABELS and size==104)
    cursor=vt+64
    pages=[];headers=[]
    for tab in range(2):
        h=struct.unpack('<12I',read(TABS+tab*48,48))
        pages.append(h[6]);headers.append(h[8])
    assert all(k in keys for k in headers)
    available=[k for k in keys if k not in headers]
    phrases={k:b'' for k in keys}
    phrases[headers[0]]=b'VICEFX';phrases[headers[1]]=b'VICEFX TRAINER'
    capacities={k:1 for k in keys}
    capacities.update({headers[0]:32,headers[1]:32})
    sections={}
    for c in controls:
        if c['section'] not in sections:
            k=available.pop(0);sections[c['section']]=k
            phrases[k]=c['section'].encode();capacities[k]=32
    labels=[]
    for c in controls:
        title,desc=available.pop(0),available.pop(0)
        phrases[title]=c['label'].encode();capacities[title]=40
        phrases[desc]=c['help'].replace('\n',' ').encode();capacities[desc]=160
        labels.append((title,desc))
    addresses={}
    # Keep every text object and key at its upstream address. Only text contents
    # and pointers into the same validated string arena change.
    empty=cursor;write(cursor,b'\0');cursor+=1
    for i,k in enumerate(keys):
        size=capacities[k]
        if size==1:at=empty
        else:
            at=cursor;cursor+=size
            value=phrases[k][:size-1]
            while value:
                try:value.decode();break
                except UnicodeDecodeError:value=value[:-1]
            write(at,value+b'\0'*(size-len(value)))
        addresses[k]=at
        putq(objects+i*16,BASE+vt);putq(objects+i*16+8,BASE+at)
        assert q(LABELS+8+i*16)==k
    assert cursor<=limit,(version,hex(cursor),hex(limit))
    rows=[];at=ROWS
    while q(at):rows.append(q(at)-BASE);at+=8
    assert len(rows)==69
    descriptions=[]
    all_objects=[a for a,size,_ in lines if size==104]
    # Hide even the upstream legacy objects that are not in the live row list.
    for obj in all_objects:
        record=q(obj+96)-BASE
        if record in mem:write(record,bytes(8))
    for i,obj in enumerate(rows):
        record=q(obj+96)-BASE
        if i>=len(controls):continue
        c=controls[i];title,desc=labels[i]
        t=[0]*20
        t[0]=t[1]=pages[c['tab']]
        t[2]=sections[c['section']];t[3]=100-list(sections).index(c['section'])
        t[4],t[5]=title,desc
        t[6]=0 if c['max']==1 else 1
        t[9]=1000-i;t[11]=t[14]=c['max'];t[12]=1
        write(record,struct.pack('<20I',*t))
        putq(obj+16,BASE+CHANNEL+24+i*4)
        # Normal settings row class: no Leonida pictures or feature callbacks.
        putq(obj+88,BASE+0xe806070)
        write(obj+68,struct.pack('<I',0x10000+(0 if c['max']==1 else 6)))
        descriptions.append(addresses[desc])
    ptrbody=text.split('g_names_ptrs[]')[1].split('\n};')[0]
    ptrs=set(int(x,16) for x in re.findall(r'0x[0-9a-fA-F]+',ptrbody))
    for obj in rows:ptrs.add(obj+16)
    out=['/* Generated ViceFX-only view; upstream Leonida EE 3.4 menu ABI retained. */','#pragma once',
         'static const struct pline vfx_tab_lines[] = {']
    for a,size,old in lines:
        out.append('    {0x%xu,%d,"%s","%s"},'%(a,size,old.hex(),read(a,size).hex()))
    out+=['};','static const uint32_t vfx_tab_pointers[] = {']
    ordered=sorted(p for p in ptrs if q(p))
    out+=['    '+','.join('0x%xu'%p for p in ordered[i:i+10])+',' for i in range(0,len(ordered),10)]
    out+=['};','static const uint32_t vfx_description_rvas[] = {',
          '    '+','.join('0x%xu'%p for p in descriptions),'};']
    dest=ROOT/'generated'/version;dest.mkdir(parents=True,exist_ok=True)
    (dest/'vfx_tab.h').write_text('\n'.join(out)+'\n')
    report={'version':version,'row_addresses':rows,'label_keys':keys,'visible_rows':len(controls),
            'hidden_rows':len(rows)-len(controls),'labels':n,'text_start':vt+64,'text_end':cursor,
            'text_limit':limit,'description_rvas':descriptions,'pages':pages}
    (dest/'layout.json').write_text(json.dumps(report,indent=2)+'\n')
    print(version,len(controls),'ViceFX rows;',69-len(controls),'inactive ABI records;',n,'unchanged label keys; strings end',hex(cursor))

if __name__=='__main__':
    for version in ('01.002.001','01.003.001'):build(version)
