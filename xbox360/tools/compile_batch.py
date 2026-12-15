#!/usr/bin/env python3
"""Incremental ARM64 object checks. Not a final linked NRO build."""
import argparse, concurrent.futures, hashlib, json, os, pathlib, re, struct, subprocess
from audit_tls import sites
P = pathlib.Path

def arm64(path):
    try:
        with path.open('rb') as f: h = f.read(20)
        return h[:6] == b'\x7fELF\x02\x01' and struct.unpack_from('<HH', h, 16) == (1, 183)
    except (OSError, struct.error): return False

def main():
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('generated','sdk','devkitpro','output'):
        p.add_argument('--'+name, required=True, type=P)
    p.add_argument('--jobs', type=int, default=4)
    p.add_argument('--pch', action='store_true', help='Build and explicitly include a verified GCC precompiled header')
    p.add_argument('--limit', type=int, default=0, help='Maximum new objects; zero means all')
    a=p.parse_args()
    if not 1 <= a.jobs <= 8 or a.limit < 0: p.error('invalid jobs or limit')
    g,s,d,o=(getattr(a,n).resolve() for n in ('generated','sdk','devkitpro','output'))
    o.mkdir(parents=True,exist_ok=True)
    stamp=json.loads((g/'codegen.stamp').read_text())
    for name in stamp['outputs']:
        f=g/name
        if not f.is_file() or not f.stat().st_size: p.error('incomplete codegen output: '+name)
    sources=[g/n for n in re.findall(r'\$\{CMAKE_CURRENT_LIST_DIR\}/([^\s]+\.cpp)',(g/'sources.cmake').read_text())]
    if not sources or len(set(sources))!=len(sources): p.error('invalid source manifest')
    cc=d/'devkitA64/bin/aarch64-none-elf-g++'
    flags=['-std=c++23','-O1','-g0','-march=armv8-a','-mtune=cortex-a57','-mtp=soft','-ftls-model=local-exec','-fPIE','-D__SWITCH__','-D_GNU_SOURCE','-DSPDLOG_NO_TZ_OFFSET']
    flags+=['-I'+str(x) for x in (d/'libnx/include',s/'include',s/'switch_compat',s/'thirdparty/simde',s/'thirdparty/fmt/include',s/'thirdparty/spdlog/include',s/'thirdparty/xxHash')]
    common=hashlib.sha256(json.dumps(flags).encode())
    for f in [cc,*sorted(g.glob('*.h'))]: common.update(f.read_bytes())
    for flag in flags:
        if flag.startswith('-I'):
            for f in sorted(P(flag[2:]).rglob('*')):
                if f.is_file() and f.suffix in ('.h','.hpp','.inl','.inc'):
                    common.update(str(f).encode()); common.update(f.read_bytes())
    extra=[]
    if a.pch:
        headers=list(g.glob('*_pch.h'))
        if len(headers)!=1: p.error('expected one generated PCH header')
        header=headers[0]
        precompiled=header.with_suffix(header.suffix+'.gch')
        marker=precompiled.with_suffix('.gch.json')
        expected=common.hexdigest()
        try:
            valid_pch=json.loads(marker.read_text())=={'input':expected,'pch':hashlib.sha256(precompiled.read_bytes()).hexdigest()}
        except (OSError, ValueError): valid_pch=False
        if not valid_pch:
            temp=precompiled.with_suffix('.gch.tmp')
            subprocess.run([str(cc),*flags,'-x','c++-header',str(header),'-o',str(temp)],check=True)
            os.replace(temp,precompiled)
            marker.write_text(json.dumps({'input':expected,'pch':hashlib.sha256(precompiled.read_bytes()).hexdigest()}))
        extra=['-include',str(header),'-H','-Werror=invalid-pch']
        common.update(json.dumps(extra).encode())
    def info(src):
        h=common.copy(); h.update(src.read_bytes()); return h.hexdigest()
    def paths(src): return o/(src.stem+'.o'),o/(src.stem+'.json')
    def cached(src):
        dst,tag=paths(src)
        try: return arm64(dst) and not any(sites(dst.read_bytes())) and json.loads(tag.read_text())=={'input':info(src),'object':hashlib.sha256(dst.read_bytes()).hexdigest()}
        except (OSError, ValueError): return False
    def compile_one(src):
        dst,tag=paths(src); tmp=dst.with_suffix('.tmp'); digest=info(src)
        with dst.with_suffix('.log').open('wb') as f:
            subprocess.run([str(cc),*flags,*extra,'-c',str(src),'-o',str(tmp)],stdout=f,stderr=subprocess.STDOUT,check=True)
        if not arm64(tmp): raise RuntimeError('invalid object '+src.name)
        if any(sites(tmp.read_bytes())): raise RuntimeError('incompatible TLS instruction: '+src.name)
        if a.pch and not any(line.startswith('! ') and str(precompiled) in line for line in dst.with_suffix('.log').read_text(errors='replace').splitlines()):
            raise RuntimeError('compiler did not use the requested PCH: '+src.name)
        os.replace(tmp,dst)
        tag.write_text(json.dumps({'input':digest,'object':hashlib.sha256(dst.read_bytes()).hexdigest()}))
        print('Compiled',src.name,flush=True)
    todo=[x for x in sources if not cached(x)]
    with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs) as pool:
        results=list(pool.map(compile_one,todo[:a.limit or None]))
    valid=sum(cached(x) for x in sources)
    print(json.dumps({'verified_objects':valid,'expected_objects':len(sources),'playable':False}))

if __name__=='__main__': main()
