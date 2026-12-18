"""Verified cache bootstrap for the private Windows kit. No registry, PATH or shell edits."""
from pathlib import Path as P
import hashlib,json,os,sys,shutil,zipfile,urllib.request,tempfile,ssl
def sha(f):
    with open(f,'rb') as src:return hashlib.file_digest(src,'sha256').hexdigest()
def valid(p,digest):
    return p.is_file() and not p.is_symlink() and sha(p)==digest
def fetch(name,spec,target,mirror,offline):
    digest=spec['sha256']
    if valid(target,digest):return target
    local=mirror/(name+'.zip') if mirror else None
    part=target.with_suffix('.zip.part')
    if local and valid(local,digest):
        shutil.copyfile(local,part)
    else:
        if offline:raise IOError('Offline / Hors ligne, ZIP '+name)
        start=part.stat().st_size if part.is_file() and part.stat().st_size<spec['bytes'] else 0
        url=spec['url']
        if not url.startswith(('https://github.com/adoptium/','https://github.com/xinntao/Real-ESRGAN/releases/download/','https://dl.google.com/android/repository/')):raise ValueError(url)
        req=urllib.request.Request(url,headers={'Range':'bytes=%d-'%start} if start else {})
        with urllib.request.urlopen(req,timeout=80,context=ssl.create_default_context()) as r:
            if not r.geturl().startswith('https://'):raise IOError('HTTPS')
            if r.status==200:start=0
            elif r.status!=206 or not r.headers.get('Content-Range','').startswith('bytes %d-'%start):raise IOError('Range')
            with part.open('ab' if start else 'wb')as dst:
                while block:=r.read(1024*1024):
                    if dst.tell()+len(block)>spec['bytes']:raise IOError('Size')
                    dst.write(block)
                    if dst.tell()%(32*1024*1024)<len(block):print(name,dst.tell()//1048576,'MiB',flush=True)
    if part.stat().st_size!=spec['bytes'] or not valid(part,digest):
        part.unlink(missing_ok=True)
        raise IOError(name+' SHA-256')
    os.replace(part,target)
    return target
def ensure(root,home,fr=False,offline=False,mirror=None,names=None):
    base=(home/'tools').resolve()
    cache=(home/'downloads').resolve()
    for d in [base,cache]:
        if not d.is_relative_to(home.resolve()):raise IOError('Cache')
        d.mkdir(parents=True,exist_ok=True)
    specs=json.loads((root/'dependencies.json').read_text())
    for name,target in specs.items():
        if names is not None and name not in names:continue
        print(('Vérification de ' if fr else 'Checking ')+name,flush=True)
        folder=base/name
        todo=[]
        for key,digest in target['files'].items():
            path=folder/key
            if ':' in key or not path.resolve().is_relative_to(base):raise IOError('Path')
            if not valid(path,digest):todo.append((key,digest,path))
        if not todo:continue
        print(('Fichiers à préparer' if fr else 'Files to prepare'),len(todo),flush=True)
        src=fetch(name,target,cache/(name+'.zip'),mirror,offline)
        with zipfile.ZipFile(src) as z:
            for key,digest,path in todo:
                path.parent.mkdir(parents=True,exist_ok=True)
                with tempfile.TemporaryDirectory(dir=path.parent) as w:
                    tmp=P(w)/'part'
                    with z.open(target['base']+key) as f,tmp.open('wb') as out:
                        shutil.copyfileobj(f,out,1024*1024)
                    if not valid(tmp,digest):raise IOError('Integrity '+name+'/'+key)
                    os.replace(tmp,path)
    return base
if __name__=='__main__':
    import argparse
    p=argparse.ArgumentParser()
    p.add_argument('home',type=P);p.add_argument('--mirror',type=P);p.add_argument('--offline',action='store_true')
    a=p.parse_args()
    ensure(P(__file__).resolve().parent,a.home.resolve(),False,a.offline,a.mirror)
