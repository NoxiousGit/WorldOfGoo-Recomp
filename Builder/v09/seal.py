import json,hashlib,struct,zipfile,re,sys
from pathlib import Path as P
D=P('evidence/v09')
sha=lambda raw:hashlib.sha256(raw).hexdigest()
def parts(elf):
    assert elf[:6]==b'\x7fELF\x02\x01' and struct.unpack_from('<H',elf,18)[0]==183
    off=struct.unpack_from('<Q',elf,40)[0]
    size,n,si=struct.unpack_from('<HHH',elf,58)
    def section(i):return struct.unpack_from('<IIQQQQ',elf,off+i*size)
    strings=section(si)[4]
    out={}
    for i in range(n):
        name,typ,flags,addr,start,length=section(i)
        name=elf[strings+name:].split(b'\0',1)[0].decode()
        if name in ('.wog','.wdata'):
            out[name]=dict(address=hex(addr),bytes=length,sha256=sha(elf[start:start+length]),flags=flags)
    return out
import shutil
R=P('release/candidates/0.9')
def digest(p):
 with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def seal():
 if not __debug__:raise RuntimeError('Assertions required')
 base=P('release/candidates/0.8')
 ipa=next(P().glob('*.ipa'))
 assert digest(ipa)=='0e6bd92cef73e5ff98b6ac765df7fcef4e69ccf241423612f7921c390617d835'
 with zipfile.ZipFile(ipa) as z:assert sha(z.read('Payload/wog.app/wog'))=='e0d5c9ea658b800ebb9ca907b5d9aaeb81ae859216a2d5b643272b886a75a9a5'
 old=base/'WorldOfGoo-Recomp-0.8-arm64.apk'
 assert digest(old)=='f835b49835af73c8fc43796cd673b44f5d6d608fb94ba09ca736f77da990f97c'
 assert digest(base/'Atelier-105-Selectif.zip')=='f866515718bc750252345bc5bb305d79cfe1b46b9724c13b4df6280e7607a4cc'
 assert digest(P('release/candidates/0.7/Atelier-105.zip'))=='a924b8951dae4708f53050f601725138d453beb4a11bf68b1b3ca212b44a3246'
 with zipfile.ZipFile(old) as z: original=parts(z.read('lib/arm64-v8a/libgoo.so'))
 assert set(original)=={'.wog','.wdata'}
 assert {p.name for p in P('v09/app').glob('*.java')} >= {'Stage.java','Living.java','LocalArt.java'}
 for name in ['Living.java','Stage.java','LocalArt.java','Framing.java']:
    assert digest(P('v08/app')/name)==digest(P('v09/app')/name)
 assert P('v08/app/Launcher.java').read_text().replace('/    0.8 ','/    0.9 ')==P('v09/app/Launcher.java').read_text()
 receipt={'reference':digest(old),'ipa':digest(ipa),'sections':original}
 cert='604286e436c68a308a8024ab0638e44e3ea6cbb7fc62f264b4a1fcd8b29d0ffb'
 for k in ['personal','lab']:
    folder=P('work/v09')/k
    repeat=P('work/v09/repeat')/k
    file=folder/'WorldOfGoo-Recomp-0.9-arm64.apk'
    assert digest(file)==digest(repeat/file.name)
    pkg='org.worldofgoo.recomp'+('.lab' if k=='lab' else '')
    assert f'package="{pkg}"' in (folder/'AndroidManifest.xml').read_text()
    for d in (folder,repeat):
        assert cert in (d/'signature.txt').read_text()
    build=json.loads((repeat/'build.json').read_text())
    for path,h in build.items():
        if path.startswith('v09/'):assert digest(P(path))==h,path
    with zipfile.ZipFile(file) as z:
        assert z.testzip() is None
        assert all(n.startswith('lib/arm64-v8a/') for n in z.namelist() if n.endswith('.so'))
        assert not any(n.endswith(('.zip','.ipa','.rgba','.jks','.keystore')) for n in z.namelist())
        el=z.read('lib/arm64-v8a/libgoo.so');dex=z.read('classes.dex')
        assert parts(el)==original
        assert all(t not in el+dex for t in (b'LAB waiting',b'GEOM %d',b'systemSequence04',b'CONTROLLED trace',b'bounded system sequence',b'LAB EGL destroyed'))
        if k=='personal':assert not any(t in el+dex for t in (b'glReadPixels',b'benchRun',b'LabLease',b'Bench_observe',b'HD draw key=',b'input_to_swap_us',b'FILE08',b'COST08',b'CAP08',b'FLOW09',b'QUEUE09',b'phase09',b'benchEarly',b'measure09',b'lab05/'))
        else:assert b'measure09.lease' in dex and b'LabLease' in dex
    target=R/(file.name if k=='personal' else file.name.replace('arm64','LAB-arm64'))
    if not target.exists():shutil.copyfile(file,target)
    assert digest(target)==digest(file)
    receipt[k]=dict(package=pkg,certificate=cert,apk=digest(target),repeat=digest(repeat/file.name),so=sha(el),sources={p:h for p,h in build.items() if p.startswith('v09/')})
    print(k,digest(target))
 pack=R/'Atelier-105-Etendu.zip'
 assert digest(pack)==digest(P('work/v09/Atelier-repeat.zip'))
 with zipfile.ZipFile(pack) as z:
    assert not z.testzip() and len(z.namelist())==235
    for r in json.loads((D/'palette.json').read_text(encoding='utf8')):assert sha(z.read('objects/'+r['sha']))==r['sha']
 receipt['pack']=digest(pack)
 (D/'artifact.json').write_text(json.dumps(receipt,indent=1))
 print('verified')
if __name__=='__main__':seal()
