"""Strict diagnostic. Package generation, scene data and rule implementations are excluded."""
from pathlib import Path
import hashlib,json,zipfile,sys,tarfile,io
import build as b
import linkage,objc
from nib.decode import decode_ipa
from inventory import ipa,prefix,sha
from arm64_image import audit_placement,elf,macho

out=Path('work/strict')
ev=Path('evidence/strict')
def generate(meta,nib):
    if nib['mainNib']!='MainWindow_iPad.nib' or nib['visibleWindows']:raise ValueError('unexpected launch graph')
    cls=meta['classes']
    q=json.dumps
    lines=['static const struct {const char *name;unsigned slot,bytes;bool early;} classes[]={']
    methods=[]
    for k,row in cls.items():
        lines.append('{%s,%d,%d,%d},'%(q(k),row['address'],row['size'],row['load']))
        for typ in ('instance','static'):
            for sel,val in row[typ].items():
                methods.append('{%d,%d,%s,%s,%d},'%(row['address'],typ=='static',q(sel),q(val['encoding']),val['imp']))
    lines+=['};','static const struct {unsigned slot;bool type;const char *sel,*encoding;unsigned imp;} methods[]={',*methods,'};']
    lines.append('static const struct {unsigned slot,size;} ivars[]={')
    for c in cls.values():
        for field in c['ivars'].values():
            if field['offset']+field['size']>c['size']:raise ValueError('ivar')
            lines.append('{%d,%d},'%(c['address'],field['offset']))
    lines+=['};',f"static constexpr unsigned entry={meta['entry']};"]
    lines.append('static const struct {int id;const char *name;} objects[]={')
    objects={row['id']:row for row in nib['objects']}
    for i in nib['topLevel']:
        obj=objects[i]
        name=obj.get('proxy',obj['class'])
        if name not in cls and name not in ('UIWindow','IBFilesOwner','IBFirstResponder'):raise ValueError(name)
        lines.append('{%d,%s},'%(i,q(name)))
    lines+=['};','static const struct {int source,dest;const char *selector;} outlets[]={']
    for link in nib['outlets']:
        label=link['label'];sel='set'+label[0].upper()+label[1:]+':'
        c=objects[link['source']]
        if c['class'] in cls:
            desc=cls[c['class']]['instance'][sel]
            if desc['encoding']!='v24@0:8@16':raise ValueError(sel)
        elif c.get('proxy')!='IBFilesOwner' or sel!='setDelegate:':raise ValueError(sel)
        lines.append('{%d,%d,%s},'%(link['source'],link['destination'],q(sel)))
    lines.append('};')
    (out/'meta.inc').write_text('\n'.join(lines)+'\n')

def compile_probe():
    out.mkdir(parents=True,exist_ok=True);ev.mkdir(parents=True,exist_ok=True)
    b.run(sys.executable,'-B','tools/inventory.py')
    for name,flags in [('asm',['--disassemble','--no-show-raw-insn']),('link',['--bind','--lazy-bind','--weak-bind','--rebase'])]:
        b.run(b.objdump,'--macho','--arch=arm64',*flags,'work/wog',output=b.out/name)
    starts=[int(s,16) for s in Path('work/f64').read_text().splitlines()]
    if len(starts)!=3706 or starts!=sorted(set(starts)):raise ValueError('function starts')
    (out/'starts.inc').write_text('static constexpr unsigned starts[]={'+','.join(map(str,starts))+'};\n')
    meta=objc.extract()
    (ev/'objc.json').write_text(json.dumps(meta,indent=2))
    nib,_=decode_ipa()
    generate(meta,nib)
    rows=linkage.tables(Path('work/link').read_text().splitlines())[1]
    import re
    for provider,name in re.findall(r'BIND\("([^"]+)","([^"]+)"',Path('native/platform.cpp').read_text()):
        if not any(n==name and provider==p for n,_,p in rows.values()):raise ValueError(name)
        linkage.ADAPTERS[name]=provider
    # Only the narrow streams exercised in the independent +dc468 fixture.
    proof=json.loads((ev/'cxx/slots.json').read_text())
    if proof['slice']!=sha(Path('work/arm64').read_bytes()) or proof['libcxx']!=sha(
        (b.ndk.parent/'sysroot/usr/lib/aarch64-linux-android/libc++_static.a').read_bytes()):raise ValueError('stream ABI proof')
    registered={}
    for s in proof['rows']:
        if s['android'].startswith('apple_'):continue
        name=s['apple'];target=s['android']
        if rows[int(s['offset'],16)]!=(name,0,'libc++') or target!=name[1:].replace('St3__1','St6__ndk1'):raise ValueError(name)
        registered[name]=target
        linkage.ADAPTERS[name]='libc++'
    (out/'streams.inc').write_text(''.join(
        f'extern "C" const unsigned char stream_{i}[] asm("{target}");\n' for i,target in enumerate(registered.values()))+
        'static const struct {const char *name;uintptr_t p;} streams[]={\n'+
        ''.join('{"%s",(uintptr_t)stream_%d},\n'%(name,i) for i,name in enumerate(registered))+'};\n')
    linkage.main()
    (out/'count.inc').write_text(f'#define NIMPORTS {len(rows)}\n')
    with zipfile.ZipFile(ipa) as z:
        config=z.read(prefix+'properties/config.txt')
        files={}
        manifest=sorted(item.filename[len(prefix):] for item in z.infolist()
                        if item.filename.startswith(prefix) and not item.is_dir())
        (out/'files.inc').write_text('static const char *const fileNames[]={\n'+
            ',\n'.join(json.dumps(p) for p in manifest)+'};\n')
        for item in z.infolist():
            if not item.filename.startswith((prefix+'properties/',prefix+'res/')) or item.is_dir():continue
            name=item.filename[len(prefix):]
            if not re.fullmatch(r'(?:properties|res)/(?:[A-Za-z0-9_ .-]+/)*[A-Za-z0-9_ ().-]+',name) or '..' in name:raise ValueError(name)
            files[name]=item
        with tarfile.open(out/'resources.tar','w',format=tarfile.USTAR_FORMAT) as tar:
            for name,item in sorted(files.items()):
                info=tarfile.TarInfo(name);blob=z.read(item)
                info.size=len(blob);info.mode=0o600
                tar.addfile(info,io.BytesIO(blob));files[name]=sha(blob)
        (ev/'bundle.json').write_text(json.dumps(files,indent=2))
        (out/'config.txt').write_bytes(config)
    link()

def link():
    target=out/'launch'
    b.run(b.ndk/'llvm-strip.exe','--strip-debug','-o',out/'libopenal.so',out/'provider/libopenal.so')
    b.run(b.ndk/'clang.exe','--target=aarch64-linux-android30','-fPIC','-pie','-O2','-fno-exceptions','-fno-rtti',
          '-ffixed-x18','-fno-strict-aliasing','-Iwork','-Iwork/strict','-Iwork/strict/openal-soft-1.24.3/include','-Wall','-Werror',
          'native/platform.cpp','native/dispatch.S','native/image.S',
          '-Wl,--section-start=.wog=0x40000,--section-start=.wdata=0x15c000,-z,max-page-size=16384,-z,defs',
          '-Wl,-rpath,$ORIGIN','-Lwork/strict','-lopenal','-lOpenSLES','-llog','-landroid','-ljnigraphics','-lEGL','-lGLESv1_CM','-lm','-lc++_static','-lc++abi','-Wl,--exclude-libs,ALL,--gc-sections','-o',target)
    data=target.read_bytes();guest=Path('work/arm64').read_bytes()
    audit_placement(guest,data,macho(guest)[0],elf(data),['__TEXT','__DATA'],0x40000,16384)
    b.run(b.ndk/'llvm-readelf.exe','-l','-d','--dyn-syms',target,output=ev/'elf.txt')
    inputs=['build.py','native/image.S','native/runtime.cpp','native/display.hpp','native/player.hpp','native/audio.hpp','native/ima4.hpp','native/bitmap.hpp','work/strict/libopenal.so','strict/provider.py','native/events.hpp','native/defaults.hpp','work/strict/streams.inc','evidence/strict/cxx/slots.json','native/touch.hpp','native/dispatch.S','native/platform.cpp',
        'strict/bootstrap.py','strict/objc.py','strict/nib/decode.py','tools/inventory.py','tools/linkage.py','generic/arm64_image.py',
        'work/arm64','work/strict/resources.tar','work/strict/config.txt','work/fix.inc','work/strict/files.inc','work/strict/starts.inc','work/strict/meta.inc','work/strict/count.inc',str(target)]
    hashes={Path(p).as_posix():sha(Path(p).read_bytes()) for p in inputs}
    (ev/'build.json').write_text(json.dumps(hashes,indent=2))
    print('diagnostic PIE',sha(data))

