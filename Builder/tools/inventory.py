from pathlib import Path
import struct as st, json, zipfile, collections, hashlib, plistlib, xml.etree.ElementTree as ET
ipa=Path('World_of_Goo_1.6_ios_8.0.ipa')
sha=lambda b:hashlib.sha256(b).hexdigest()
prefix='Payload/wog.app/'
def save(name,data):
    Path('evidence',name+'.json').write_text(json.dumps(data,ensure_ascii=False,indent=2),encoding='utf8')
def parse(data,wide):
    at=32 if wide else 28
    out=dict(sha256=sha(data),segments={},sections={},dylibs=[])
    for _ in range(st.unpack_from('<I',data,16)[0]):
        cmd,size=st.unpack_from('<II',data,at)
        b=data[at:at+size]
        at+=size
        if cmd in (1,25):
            name=b[8:24].rstrip(b'\0').decode()
            fmt='Q' if wide else 'I'
            addr,sz,off,n,_,prot,count=st.unpack_from('<4'+fmt+'3I',b,24)
            out['segments'][name]=[addr,sz,off,n,prot]
            for j in range(count):
                pos=(72+80*j if wide else 56+68*j)
                sec=b[pos:pos+16].rstrip(b'\0').decode()
                out['sections'][name+','+sec]=st.unpack_from('<2'+fmt+'I',b,pos+32)
        elif cmd in (0x21,0x2c):out['cryptid']=st.unpack_from('<I',b,16)[0]
        elif cmd==0x26:
            pos,n=st.unpack_from('<II',b,8)
            starts=[];last=shift=d=0
            for c in data[pos:pos+n]:
                d|=(c&127)<<shift
                if c&128:shift+=7;continue
                if not d:break
                last+=d;starts.append(last);shift=d=0
            out['starts']=len(starts)
            Path('work', 'f64' if wide else 'f32').write_text('\n'.join(map(hex,starts)))
        elif cmd in (12,0x80000018):out['dylibs'].append(b[24:].split(b'\0')[0].decode())
        elif cmd==0x80000028:out['main']=st.unpack_from('<Q',b,8)[0]
        elif cmd==2:out['symbols']=st.unpack_from('<I',b,12)[0]
        elif cmd==0xb:out['dynamic_symbols']=st.unpack_from('<6I',b,8)
    return out
def main():
    for p in ('work','evidence'):Path(p).mkdir(exist_ok=True)
    h=sha(ipa.read_bytes())
    if h!='0e6bd92cef73e5ff98b6ac765df7fcef4e69ccf241423612f7921c390617d835':raise ValueError('IPA')
    z=zipfile.ZipFile(ipa)
    get=lambda k:z.read(prefix+k)
    p=plistlib.loads(get('Info.plist'))
    exe=get('wog')
    if sha(exe)!='e0d5c9ea658b800ebb9ca907b5d9aaeb81ae859216a2d5b643272b886a75a9a5':raise ValueError('wog')
    Path('work/wog').write_bytes(exe)
    report=dict(ipa=h,size=ipa.stat().st_size,exe=sha(exe),version=p['CFBundleShortVersionString'],build=p['CFBundleVersion'])
    for j in range(st.unpack_from('>I',exe,4)[0]):
        cpu,sub,off,n,align=st.unpack_from('>5I',exe,8+20*j)
        arch={12:'armv7',0x100000c:'arm64'}[cpu]
        data=exe[off:off+n]
        v=report[arch]=parse(data,arch=='arm64')
        v.update(cpu=cpu,sub=sub,slice_offset=off)
        print(arch,v['starts'],v['cryptid'],v['dynamic_symbols'])
        if v['cryptid'] or v['starts']!={'arm64':3706,'armv7':4087}[arch]:raise ValueError(arch)
        Path('work',arch).write_bytes(data)
    names=[n[len(prefix):] for n in z.namelist() if n.startswith(prefix) and not n.endswith('/')]
    report['extensions']=collections.Counter(Path(n).suffix for n in names)
    report['png_types']=collections.Counter(get(n)[12:16].decode('ascii','replace') for n in names if n.endswith('.png'))
    report['settings']=[n.split('/')[1] for n in names if n.endswith('.strings')]
    report['pairs']=sum(n+'64' in names for n in names if n.endswith('.binltl'))
    save('inventory',report)
    levels={};errors={};tags=collections.defaultdict(collections.Counter)
    for n in names:
        ext=Path(n).suffix
        if ext not in ('.xml','.scene','.level','.resrc'):continue
        try:r=ET.fromstring(get(n))
        except Exception as e:errors[n]=str(e);continue
        tags[ext].update(i.tag for i in r.iter())
        if ext=='.level':
            levels[Path(n).stem]=dict(file=n,sha256=sha(get(n)),scene=n[:-5]+'scene' in names,
                resources=n[:-5]+'resrc' in names,attributes=r.attrib,balls=collections.Counter(i.get('type') for i in r.iter('BallInstance')),strands=len(r.findall('Strand')),cameras=[i.attrib for i in r.iter('camera')])
    save('levels',levels);save('formats',dict(tags=tags,errors=errors))
    print(len(levels),list(errors.items())[:4],report['png_types'])
    tables=[]
    for f in ('text.xml','text.jp.xml'):
        raw=get('properties/'+f)
        # The shipped Japanese table lacks one closing quote. Repair only the audit buffer.
        r=ET.fromstring(raw.replace(b'jp="achievements />',b'jp="achievements" />'))
        tables.append({i.get('id'):i.attrib for i in r.iter('string')})
    keys={k for k,v in tables[0].items() if v.get('text','').strip()}
    languages={}
    for t in tables:
        for lang in sorted(set().union(*(v.keys() for v in t.values()))-{'id'}):
            if lang=='text' and t is tables[1]:continue
            present={k for k,v in t.items() if v.get(lang,'').strip()}
            languages[lang]=dict(covered=len(keys&present),missing=sorted(keys-present),same=sum(t[k][lang]==tables[0][k]['text'] for k in keys&present))
    print(len(keys),{l:v['covered'] for l,v in languages.items()})
    save('languages',dict(base=len(keys),tables=[len(t) for t in tables],languages=languages))
if __name__=='__main__':main()
