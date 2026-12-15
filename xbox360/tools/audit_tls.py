#!/usr/bin/env python3
"""Reject direct TPIDR_EL0 reads in executable sections of ARM64 ELF or GNU ar files."""
import argparse
import struct
from pathlib import Path

def sites(data):
    if data[:6] != b'\x7fELF\x02\x01' or struct.unpack_from('<H',data,18)[0] != 183:
        raise ValueError("expected ELF64 little-endian AArch64")
    shoff=struct.unpack_from('<Q',data,40)[0]
    ents,num=struct.unpack_from('<HH',data,58)
    if ents != 64 or not num or shoff+ents*num > len(data):
        raise ValueError("invalid section table")
    for i in range(num):
        _,typ,flags,addr,off,size,*_=struct.unpack_from('<IIQQQQIIQQ',data,shoff+i*ents)
        if not flags&4 or typ==8:
            continue
        if off+size>len(data):
            raise ValueError("invalid executable section bounds")
        for j,(word,) in enumerate(struct.iter_unpack('<I',data[off:off+size//4*4])):
            if word&0xffffffe0==0xd53bd040:
                yield (i,j*4)

def members(data):
    if data[:8]!=b'!<arch>\n':
        yield '',data
        return
    off=8
    names=b''
    while off<len(data):
        if off+60>len(data):
            raise ValueError("truncated archive header")
        h=data[off:off+60]
        if h[58:60]!=b'\x60\n':
            raise ValueError("invalid archive header")
        name=h[:16].decode().strip()
        size=int(h[48:58])
        end=off+60+size
        if end>len(data):
            raise ValueError("truncated archive member")
        obj=data[off+60:end]
        if name=='//':
            names=obj
        elif name.startswith('/') and name[1:].isdigit():
            n=int(name[1:])
            if n>=len(names):
                raise ValueError("invalid long archive name")
            yield names[n:].split(b'/\n',1)[0].decode(),obj
        elif name not in ('/','/SYM64/'):
            if name.startswith('#1/'):
                raise ValueError("unsupported BSD archive member")
            yield name.rstrip('/'),obj
        off=end+(size%2)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('files',type=Path,nargs='+')
    args=p.parse_args()
    total=0
    for path in args.files:
        count=0
        for name,data in members(path.read_bytes()):
            for section,offset in sites(data):
                print(f'{path}({name}): section {section} +0x{offset:x}: direct TPIDR_EL0 read')
                count+=1
        print(f'{path}: {count} direct TLS reads')
        total+=count
    return int(total!=0)

if __name__=='__main__':
    raise SystemExit(main())
