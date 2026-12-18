"""Local pack producer, reusable independently of Android signing. No downloads."""
from pathlib import Path as P
import argparse,hashlib,json,zipfile,sys,os,platform,tempfile
ROOT=P(__file__).resolve().parent.parent
IPA='0e6bd92cef73e5ff98b6ac765df7fcef4e69ccf241423612f7921c390617d835'
EXE='e0d5c9ea658b800ebb9ca907b5d9aaeb81ae859216a2d5b643272b886a75a9a5'
def sha(p):
 with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def build(src,out,fr=False):
 def say(en,f):print(f if fr else en,flush=True)
 say('Checking local input','Contrôle de l’IPA locale')
 if not src.is_file() or sha(src)!=IPA:raise ValueError('SHA-256 IPA')
 with zipfile.ZipFile(src) as z,z.open('Payload/wog.app/wog') as f:
    if hashlib.file_digest(f,'sha256').hexdigest()!=EXE:raise ValueError('SHA-256 Mach-O')
 sys.path.insert(0,str(ROOT/'v07'))
 from recipe import generate
 import pack as extension,cv2
 src=src.resolve();out=out.resolve()
 import numpy,PIL,zlib
 out.mkdir(exist_ok=True,parents=True)
 pack=out/'Atelier-105-Etendu.zip';path=out/'receipt.json'
 pins=ROOT/'v09/app/hd-keys.tsv';inventory=ROOT/'evidence/v06'
 config={'abi':'WOG105-GL1-RGBA8-PM-1','source':IPA,'executable':EXE,'keys':sha(pins),'recipe':sha(ROOT/'v07/recipe.py'),'graphics':sha(inventory/'graphics.csv'),'numpy':numpy.__version__,'pillow':PIL.__version__,'zlib':zlib.ZLIB_RUNTIME_VERSION,'python':platform.python_version(),'backend':'CPU','opencv':cv2.__version__,'extension':sha(ROOT/'v09/pack.py'),'evidence':{k:sha(ROOT/'evidence/v08'/(k+'.csv'))for k in ['sources','multi','familles','pixels07','ablation']}}
 if pack.exists() or path.exists():
    info=json.loads(path.read_text()) if path.is_file() else {}
    if info.get('pack')!='715572db433c643d1eb7aae5c1d22eaa309cf630de3565cc2c7e7950f541b19d' or info.get('config')!=config or not pack.is_file() or info.get('pack')!=sha(pack):raise ValueError('Choose an empty output directory / Choisir un dossier vide')
    say('Verified cached build','Cache vérifié');return info
 say('Building a separate graphics pack','Création du pack graphique séparé')
 with tempfile.TemporaryDirectory(prefix='w09-',dir=out) as td:
    temp=P(td)/pack.name
    b=P(td)/'B.zip'
    keys,pal=generate(b,src,inventory,False)
    prev=P.cwd()
    try:
        os.chdir(ROOT)
        extension.make(temp,source=src,basezip=b,records=pal)
    finally:os.chdir(prev)
    assert len(keys)==71 and len(pal)==71
    keys=pins.read_text().splitlines()
    assert len(keys)==234
    if sha(temp)!='715572db433c643d1eb7aae5c1d22eaa309cf630de3565cc2c7e7950f541b19d':raise ValueError('Pack checksum / Empreinte du pack')
    assert len(set(keys))==len(keys)
    with zipfile.ZipFile(temp) as z:assert len(z.namelist())==len(keys)+1 and z.testzip()==None
    info=dict(config=config,pack=sha(temp),objects=len(keys),bytes=temp.stat().st_size)
    manifest=P(td)/path.name;manifest.write_text(json.dumps(info,indent=1))
    temp.rename(pack);manifest.rename(path)
 return info
if __name__=='__main__':
 if not __debug__:raise RuntimeError('Checks required')
 p=argparse.ArgumentParser();p.add_argument('ipa',type=P);p.add_argument('output',type=P);p.add_argument('--lang',choices=['en','fr'],default='en')
 x=p.parse_args();print(build(x.ipa,x.output,x.lang=='fr')['pack'])
