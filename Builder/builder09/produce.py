"""Private Windows production harness. No device or network actions."""
from pathlib import Path as P
import argparse,os,sys,zipfile,json,shutil,hashlib,tempfile,secrets,struct,subprocess as sp,re,platform
ROOT=P(__file__).resolve().parents[1]
CFG=ROOT/'evidence/v09/artifact.json'
TOOLS=ROOT/'BuilderData/tools'
def ready(home,fr,offline,hdOnly=False):
 global TOOLS,JDK,SDK,NDK
 sys.path.insert(0,str(ROOT/'builder09'))
 from cache import ensure
 TOOLS=ensure(ROOT/'builder09',home,fr,offline,names={'realesrgan-0.2.5.0'} if hdOnly else None)
 JDK=TOOLS/'jdk25/bin'
 SDK=TOOLS/'build-tools-36.0.0'
 NDK=TOOLS/'ndk-r29-arm64/toolchains/llvm/prebuilt/windows-x86_64/bin'
REF=json.loads(CFG.read_text())
def sha(p):
 with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def data(b):return hashlib.sha256(b).hexdigest()
def publish(p,dst):
 if dst.exists():
    if sha(p)!=sha(dst):raise FileExistsError(dst.name)
    return
 with tempfile.TemporaryDirectory(dir=dst.parent) as t:
    q=P(t)/dst.name;shutil.copyfile(p,q)
    if sha(p)!=sha(q):raise IOError(dst.name)
    q.rename(dst)
def check(ipa):
 if not __debug__ or platform.machine().lower() not in ('amd64','x86_64') or os.name!='nt' or sys.version_info<(3,11):raise RuntimeError('Python 3.11+ Windows x64')
 if not ipa.is_file() or sha(ipa)!=REF['ipa']:raise ValueError('IPA SHA-256')
 with zipfile.ZipFile(ipa)as z:exe=z.read('Payload/wog.app/wog')
 if data(exe)!='e0d5c9ea658b800ebb9ca907b5d9aaeb81ae859216a2d5b643272b886a75a9a5':raise ValueError('Mach-O')
 assert exe[:4]==b'\xca\xfe\xba\xbe'
 entries=[struct.unpack_from('>5I',exe,8+20*j)for j in range(struct.unpack_from('>I',exe,4)[0])]
 [(cpu,sub,off,n,align)]=[v for v in entries if v[0]==0x100000c]
 raw=exe[off:off+n]
 assert len(raw)==n and data(raw)==json.loads((ROOT/'evidence/strict/build.json').read_text())['work/arm64']
 return raw
def tools():
 paths=[JDK/(s+'.exe') for s in ('java','javac','keytool')]+[SDK/f for f in ('aapt2.exe','zipalign.exe','lib/apksigner.jar','lib/d8.jar')]+[NDK/f for f in ('clang.exe','llvm-readelf.exe','ld.lld.exe')]+[TOOLS/'platform-36.1/android.jar',NDK.parent/'sysroot/usr/lib/aarch64-linux-android/libc++_static.a']
 missing=[p.name for p in paths if not p.is_file()]
 if missing:raise FileNotFoundError('WOG_TOOLS: '+', '.join(missing))
 return {p.relative_to(TOOLS).as_posix():sha(p)for p in paths}
def signer(home):
 # Keep the randomly generated keystore and credential outside the output and source distribution.
 path=home/'identity'
 if not path.exists():
    with tempfile.TemporaryDirectory(dir=home)as tmp:
        folder=P(tmp)/'identity';folder.mkdir()
        pw=secrets.token_urlsafe(40)
        sp.run([JDK/'keytool.exe','-genkeypair','-storetype','PKCS12','-alias','local','-keystore',folder/'local.p12','-storepass:env','WOG_BUILD_PW','-keyalg','RSA','-keysize','3072','-dname','CN=Local Android Build','-validity','10000','-noprompt'],env=dict(os.environ,WOG_BUILD_PW=pw),check=True,stdout=sp.DEVNULL,stderr=sp.PIPE)
        (folder/'signing.pass').write_text(pw,encoding='ascii')
        folder.rename(path)
 key=path/'local.p12';pwfile=path/'signing.pass'
 if not(key.is_file() and pwfile.is_file()):raise ValueError('Incomplete identity / IdentitÃƒÂ© incomplÃƒÂ¨te')
 cert=sp.check_output([JDK/'keytool.exe','-exportcert','-alias','local','-keystore',key,'-storepass:env','WOG_BUILD_PW'],env=dict(os.environ,WOG_BUILD_PW=pwfile.read_text().strip()))
 fp=data(cert)
 assert fp!=REF['personal']['certificate']
 return fp
def stage(w,ipa,raw,cert):
 src=json.loads((ROOT/'evidence/strict/build.json').read_text())
 def cp(n,expected=None):
    dest=w/n;dest.parent.mkdir(parents=True,exist_ok=True)
    shutil.copyfile(ROOT/n,dest)
    if expected and sha(dest)!=expected:raise ValueError(n)
 for n,h in src.items():
    if n in ['work/arm64','work/strict/resources.tar','work/strict/launch']:continue
    if n=='work/strict/config.txt':
        with zipfile.ZipFile(ipa) as z:cfg=z.read('Payload/wog.app/properties/config.txt')
        assert data(cfg)==h
        path=w/n;path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(cfg)
    else:cp(n,h)
 (w/'work/arm64').write_bytes(raw)
 for f in (ROOT/'work/strict/openal-soft-1.24.3/include').rglob('*.h'):cp(f.relative_to(ROOT))
 for n in ['evidence/strict/bundle.json','android/LauncherText.java','android/IpaVerifier.java','generic/immutable_output.py']:cp(n)
 for n,h in REF['personal']['sources'].items():cp(n,h)
 # No previous APK, executable probe, personal keys or copy of work/arm64 is used.
 del src['work/strict/launch']
 (w/'evidence/strict/build.json').write_text(json.dumps(src,indent=2))
 shutil.copyfile(ipa,w/'input.ipa')
 patch=json.loads((ROOT/'evidence/v091/final/artifact.json').read_text())
 if patch['sections']!=REF['sections'] or patch['compatiblePack']!=REF['pack']:raise ValueError('Reference mismatch')
 for f,k in [('build091.py','patch'),('corrected.py','revision'),('pages.hpp','pages')]:cp('v091/'+f,patch[k])
 cp('evidence/v09/artifact.json')
 cp('builder09/recipe.py')
 mf=json.loads((ROOT/'manifest.json').read_text())
 for k,h in mf['files'].items():
    if k.startswith(('v092/','v093/','v094/','v100/rc9/')) or k in ('v100/rc9.py','v100/rc9_resources.py','v100/material_inventory.py','evidence/v07/couverture.csv'):cp(k,h)
 return {f.relative_to(w).as_posix():sha(f)for f in sorted(w.rglob('*'))if f.is_file()}
def main():
 p=argparse.ArgumentParser()
 p.add_argument('--offline',action='store_true')

 p.add_argument('ipa',type=P);p.add_argument('output',type=P);p.add_argument('--lang',choices=['en','fr'],default='en')
 p.add_argument('--home',type=P,required=True);p.add_argument('--mode',choices=['check','apk','pack','both'],default='both')
 p.add_argument('--rebuild',action='store_true')
 x=p.parse_args()
 def say(a,b):print(b if x.lang=='fr' else a,flush=True)
 say('Validating IPA and ARM64 slice','VÃƒÂ©rification IPA et tranche ARM64')
 ipa=x.ipa.resolve();home=x.home.resolve();out=x.output.resolve()
 raw=check(ipa)
 if not __debug__:raise ValueError('Python assertions')
 for d,m in [(ROOT,'manifest.json'),(ROOT/'builder09/runtime','manifest-runtime.json')]:
    for key,h in json.loads((d/m).read_text())['files'].items():
        path=d/key
        if not path.resolve().is_relative_to(d) or sha(path)!=h:raise ValueError('File integrity / IntÃƒÂ©gritÃƒÂ© '+key)
 
 if home==out or home.is_relative_to(out) or out.is_relative_to(home):raise ValueError('Output and cache must be separate / SÃƒÂ©parer sortie et cache')
 if x.mode=='pack':ready(home,x.lang=='fr',x.offline,True)
 if x.mode!='pack':
    say('Checking local tools','ContrÃƒÂ´le des outils locaux')
    ready(home,x.lang=='fr',x.offline)
    pins=tools()
 if x.mode in ('both','pack','check'):
    import PIL,numpy,cv2
 if x.mode=='check':say('Ready','PrÃƒÂªt');return
 if x.mode in ('both','apk'):
    home.mkdir(exist_ok=True,parents=True);out.mkdir(exist_ok=True,parents=True)
    say('Checking local signing identity','VÃƒÂ©rification du certificat local')
    cert=signer(home);print('SHA-256',cert,flush=True)
    with tempfile.TemporaryDirectory(dir=home,prefix='w-')as t:
        w=P(t);inputs=stage(w,ipa,raw,cert)
        spec=dict(inputs=inputs,tools=pins,cert=cert,python=platform.python_version(),engine=sha(P(__file__)))
        cache=home/'cache'/data(json.dumps(spec,sort_keys=True).encode())[:16];cache.mkdir(exist_ok=True,parents=True)
        target=cache/'WorldOfGoo-1.0-Local-arm64.apk';receipt=cache/'build.json'
        if x.rebuild or not(target.is_file() and receipt.is_file()):
            say('Compiling ARM64 and signing locally','Compilation ARM64 et signature locale')
            result=sp.run([sys.executable,'-B','-X','utf8','builder09/recipe.py'],cwd=w,env=dict(os.environ,WOG_LOCAL_CERT=cert,WOG_TOOLS=str(TOOLS),LOCAL_KEY_HOME=str(home/'identity')),stdout=sp.PIPE,stderr=sp.STDOUT)
            if result.returncode:
                print(result.stdout.decode('utf8','replace')[-1700:]);raise RuntimeError('Compilation')
            signed=w/'work/v100/rc9/personal/WorldOfGoo-Recomp-1.0-arm64.apk'
            publish(signed,target)
            manifest=w/'build-receipt.json';manifest.write_text(json.dumps(dict(spec=spec,sha256=sha(signed)),indent=1))
            publish(manifest,receipt)
        else:say('Checking cached signature and content','VÃƒÂ©rification de la signature et du cache')
        checkrec=json.loads(receipt.read_text())
        if checkrec!={'spec':spec,'sha256':sha(target)}:raise ValueError('Cache SHA-256')
        response=sp.check_output([JDK/'java.exe','-jar',SDK/'lib/apksigner.jar','verify','--print-certs',target],stderr=sp.PIPE).decode()
        assert 'certificate SHA-256 digest: '+cert in response
        info=sp.check_output([SDK/'aapt2.exe','dump','badging',target]).decode()
        if "package: name='org.worldofgoo.recomp' versionCode='23' versionName='1.0'" not in info or "native-code: 'arm64-v8a'" not in info or 'application-debuggable' in info:raise ValueError('Package')
        sys.path.insert(0,str(ROOT/'v09'))
        from seal import parts
        with zipfile.ZipFile(target) as z:
            expected=json.loads((ROOT/'evidence/final/reference.json').read_text())['native']
            assert parts(z.read('lib/arm64-v8a/libgoo.so'))==expected
            assert b'Bench_observe'not in z.read('lib/arm64-v8a/libgoo.so')
        publish(target,out/target.name);publish(receipt,out/'build-receipt.json')
        print('APK',sha(target),flush=True)
 if x.mode in ('both','pack'):
    say('Separate local pack','Pack local sÃƒÂ©parÃƒÂ©')
    cacheHD=home/'hd-ai';cacheHD.mkdir(exist_ok=True,parents=True)
    hdPack=cacheHD/'WorldOfGoo-HD-1.0-RC1.zip'
    if not hdPack.exists():
        sp.run([sys.executable,'-B','-X','utf8',ROOT/'v100/production_ai.py'],cwd=ROOT,env=dict(os.environ,WOG_HD_IPA=str(ipa),WOG_HD_CACHE=str(cacheHD),WOG_HD_TOOLS=str(TOOLS/'realesrgan-0.2.5.0')),check=True)
    manifest=json.loads((cacheHD/'receipt.json').read_text())
    if sha(hdPack)!=manifest['sha256']:raise ValueError('HD cache SHA-256')
    (out/'HD').mkdir(exist_ok=True,parents=True)
    publish(hdPack,out/'HD/WorldOfGoo-HD-1.0.zip')
    publish(cacheHD/'receipt.json',out/'HD/receipt.json')

 say('Complete','TerminÃƒÂ©')
if __name__=='__main__':main()
