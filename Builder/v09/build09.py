"""Build the private app from the pinned strict probe, without modifying its evidence."""
import sys, os, json, zipfile, hashlib, shutil, re
from pathlib import Path as P
sys.path.insert(0,str(P(__file__).resolve().parents[1]))
import build as b
from build import run,java,ndk,bt,jar,jdk,audit_placement,elf,macho
sha=lambda p:hashlib.sha256(P(p).read_bytes()).hexdigest()
src=P('v09/app')
diag='--lab' in sys.argv
avd='--avd' in sys.argv
if avd and not diag:raise ValueError('AVD only supported with --lab')
out=P('work/v09')/('qa' if avd and '--qa' in sys.argv else 'avd' if avd else 'lab' if diag else 'personal')
if '--repeat' in sys.argv:out=P('work/v09/repeat')/out.name
out.mkdir(parents=True,exist_ok=True)
pin=json.loads(P('evidence/strict/build.json').read_text())
for name,digest in pin.items():
    if name!='work/strict/resources.tar' and sha(name)!=digest:raise ValueError(name)
ipa=next(P('.').glob('*.ipa'))
if sha(ipa)!='0e6bd92cef73e5ff98b6ac765df7fcef4e69ccf241423612f7921c390617d835':raise ValueError('ipa')
def replace(text,old,new):
    if text.count(old)!=1:raise ValueError(old)
    return text.replace(old,new)
def between(text,a,z,new):
    i=text.index(a);j=text.index(z,i)
    return text[:i]+new+'\n'+text[j:]
def compose():
    # Only platform adapters. No guest edits. Never include the CLI packet player or the probe's readback.
    read=lambda n:(P('native')/n).read_text()
    runtime=read('runtime.cpp')
    runtime=between(runtime,'static void allocationSites()', 'static Chunk *checked','')
    runtime=runtime.replace('printf("STOP','LOG("STOP')
    (out/'runtime.cpp').write_text(runtime)
    disp=replace(read('display.hpp'),'EGL_SURFACE_TYPE,EGL_PBUFFER_BIT','EGL_SURFACE_TYPE,EGL_PBUFFER_BIT|EGL_WINDOW_BIT')
    disp=replace(disp,'    EGLConfig cfg;','').replace('static EGLDisplay egl;', 'static EGLConfig cfg;\nstatic EGLDisplay egl;')
    if avd:
        disp='static bool avDouble;\n'+disp.replace('EGL_ALPHA_SIZE,8,EGL_NONE','EGL_ALPHA_SIZE,8,EGL_DEPTH_SIZE,16,EGL_NONE').replace('(int)view.rect.h,EGL_NONE','(int)view.rect.h*(avDouble?2:1),EGL_NONE')
        disp=disp.replace('EGL_OPENGL_ES_BIT,','EGL_OPENGL_ES2_BIT,').replace('EGL_CONTEXT_CLIENT_VERSION,1','EGL_CONTEXT_CLIENT_VERSION,2')
    disp=disp.replace('#include <GLES/gl.h>','#include <GLES/gl.h>\n#include "scenery.hpp"').replace('EGL_WIDTH,(int)view.rect.w','EGL_WIDTH,backing08((int)view.rect.w)')
    (out/'display.hpp').write_text(disp)
    events=read('events.hpp').split('static bool presentBuffer')[0]
    events=replace(events,'static bool preventIdle;', 'static void setIdlePolicy(bool);\nstatic bool preventIdle;')
    events=replace(events,'preventIdle=disable;', 'preventIdle=disable;setIdlePolicy(disable);')
    events=events.replace('static void playerPosition();','').replace('static GL','static GL')
    if avd:events=events.replace('#include <GLES/glext.h>','#include <GLES/glext.h>\n#include "fixed05.hpp"').replace('glRenderbufferStorageOES(target,GL_RGBA8_OES,w,h);','if(w!=view.rect.w||h!=view.rect.h)stop("AVD backing dimensions");')
    (out/'events.hpp').write_text(events+'#include "surface.hpp"\n')
    defaults=between(read('defaults.hpp'),'    if(strncmp(docs,','    int d=open(docs,',
        '    if(!strstr(docs,"/files/original-105")||strcmp(strrchr(docs,\'/\'),"/original-105"))stop("private domain");')
    defaults=replace(defaults,'    int d=domain(),fd=openat(d,".pending",',
        '''    static pthread_mutex_t writing=PTHREAD_MUTEX_INITIALIZER;
    pthread_mutex_lock(&writing);
    int d=domain();
    if(unlinkat(d,".pending",0)&&errno!=ENOENT)stop("defaults recovery");
    int fd=openat(d,".pending",''')
    defaults=replace(defaults,'    close(d);\n    printf("NSUserDefaults wrote','    if(fsync(d))stop("defaults fsync");\n    close(d);\n    pthread_mutex_unlock(&writing);\n    printf("NSUserDefaults wrote')
    if diag:defaults=defaults.replace('/files/original-105','/original-105')
    (out/'defaults.hpp').write_text(defaults)
    platform=read('platform.cpp')
    platform=replace(platform,'    puts("UNAVAILABLE AudioSessionInitialize unimpErr=-4");return -4;', '    return sessionAvailable()?0:-4;')
    platform=replace(platform,'static int audioSession(', 'static bool sessionAvailable();\nstatic int audioSession(')
    platform=between(platform,'    RESP(contact,"phase"','    RESP(dataClass,','    if(auto fn=contactMethod(self,sel))return fn;')
    platform=between(platform,'    if(const char *limit=getenv','    app.isa=','')
    platform=replace(platform,'int main(int argc','static int launch(int argc').replace('    setvbuf(stdout,nullptr,_IONBF,0);','')
    platform=platform.replace('glFramebufferRenderbufferOES",glFramebufferRenderbufferOES','glFramebufferRenderbufferOES",attachBuffer')
    platform=replace(platform,'#include "events.hpp"','#include "lifetime.hpp"\n#include "events.hpp"')
    platform=replace(platform,'"_vsnprintf",formatApple','"_vsnprintf",boundedFormat')
    platform=replace(platform,'    initLocale();prepare();','''    initLocale();prepare();
    if(at<P>(guest,0x128740)!=(P)stream_14||at<P>(guest,0x1287e0)!=(P)stream_17||
       !at<P>((P)stream_14,0)||!at<P>((P)stream_17,0))stop("stream RTTI");
#ifdef LAB
    LOG("RTTI bases %s %s",at<const char*>((P)stream_14,8),at<const char*>((P)stream_17,8));
#endif''')
    platform=platform.replace('"_glDrawElements",elements','"_glDrawElements",submit04').replace('"_glVertexPointer",glVertexPointer','"_glVertexPointer",pointArray').replace('"_glBindTexture",glBindTexture','"_glBindTexture",bindAtlas')
    platform=replace(platform,'"_glRenderbufferStorageOES",glRenderbufferStorageOES','"_glRenderbufferStorageOES",depthStorage04')
    for item in ['Framebuffers','Renderbuffers']:
        op='glDelete'+item+'OES'
        platform=replace(platform,op+'",'+op,op+'",drop'+item)
    if diag:
        player=read('player.hpp').replace('static Player *observed;', 'static Player *observed;\nstatic Player *monitor08[16];')
        player=replace(player,'    observed=(Player*)obj;','    observed=(Player*)obj;for(auto &m:monitor08)if(!m||m==observed){m=observed;break;}')
        player=replace(player,'    if(p==observed)','    for(auto &m:monitor08)if(m==p)m=nullptr;\n    if(p==observed)')
        player=replace(player,'    if(!observed)return;','''    for(auto *m:monitor08)if(m){
        auto it=m->play;SLuint32 state=0;SLmillisecond pos=0,total=0;
        auto a=(*it)->GetPlayState(it,&state);auto b=(*it)->GetPosition(it,&pos);auto c=(*it)->GetDuration(it,&total);
        LOG("AUDIO08 fd=%d last=%d state=%u at=%u len=%u rc=%u,%u,%u",m->fd,int(m==observed),state,pos,total,a,b,c);
    }
    if(!observed)return;''')
        player=replace(player,'    printf("AVAudioPlayer source','    LOG("FILE08 fd=%d path=%s",p->fd,file);\n    printf("AVAudioPlayer source')
        (out/'player.hpp').write_text(player)
    platform=replace(platform,'#include "audio.hpp"' ,'#include "audio.hpp"\n#include "audio05.hpp"')
    platform=replace(platform,'"_alcMakeContextCurrent",setAudioContext','"_alcMakeContextCurrent",switchAudio05')
    platform=re.sub(r'("OpenAL","_al[A-Z]\w*",)(al[A-Z]\w*)\);',lambda m:m[1]+'AUDIO05('+m[2]+'));',platform)
    if avd:
        for op,fn in dict(BindFramebuffer='avBindF',BindRenderbuffer='avBindR',GenFramebuffers='avGen',GenRenderbuffers='avGen',DeleteFramebuffers='avDrop',DeleteRenderbuffers='avDrop',GetRenderbufferParameteriv='avParam',RenderbufferStorage='avDepthStore',CheckFramebufferStatus='avCheck',FramebufferRenderbuffer='avAttach',DiscardFramebuffer='avDiscard').items():
            platform,n=re.subn('("_gl'+op+'(?:EXT|OES)",)\\w+',lambda m:m[1]+fn,platform)
            assert n==1,op
    for op,fn in dict(Enable='trackEnable05',Disable='trackDisable05',ColorPointer='trackColor05',DeleteTextures='deleteTextures05').items():
        platform=replace(platform,'"_gl'+op+'",gl'+op,'"_gl'+op+'",'+fn)
    platform=replace(platform,'static void texImage(', 'static void atlasWrite05();\nstatic void texImage(')
    platform=replace(platform,'    glTexImage2D(t,','    atlasWrite05();\n    glTexImage2D(t,')
    bitmap=read('bitmap.hpp').replace('    glTexSubImage2D(target,','    atlasWrite05();\n    glTexSubImage2D(target,')
    if diag:
        bitmap='''static unsigned long long pixels05(const void *p,size_t n){
    unsigned long long h=14695981039346656037ull;
    for(size_t i=0;i<n;i++)h=(h^((const unsigned char*)p)[i])*1099511628211ull;
    return h;
}
'''+bitmap.replace('    AImageDecoder_delete','    LOG("DECODE hash=%016llx wh=%zu,%zu path=%s",pixels05(rgba,4*w*h),w,h,file);\n    AImageDecoder_delete')
        bitmap=bitmap.replace('    glTexSubImage2D(target,', '    GLint currentName;glGetIntegerv(GL_TEXTURE_BINDING_2D,&currentName);LOG("UPLOAD hash=%016llx id=%d wh=%d,%d xy=%d,%d level=%d format=%x type=%x",f==GL_RGBA&&t==GL_UNSIGNED_BYTE&&data?pixels05(data,4ull*w*h):0ull,currentName,w,h,x,y,level,f,t);\n    glTexSubImage2D(target,')
    # The guest branches on the UIImage result at +dd728. Preserve that choice.
    bitmap=replace(bitmap,'if(!present(file))stop("image absent from IPA",file);','''if(!present(file)){
        auto *rel=file[0]=='/'?file+strlen(root)+1:file;
        if(strstr(rel,"//")||strstr(rel,"./"))stop("image noncanonical",file);
        for(auto *s:fileNames)if(!strcasecmp(s,rel))stop("image case mismatch",file);
        LOG("UIImage nil, absent in bundle %s",file);return nullptr;
    }''')
    platform=replace(platform,'    stop("NSLog format",fmt);','''    token=strstr(fmt,"%x");
    if(token&&!strchr(token+2,'%')&&strchr(fmt,'%')==token){
        LOG("NSLog %.*s%x%s",int(token-fmt),fmt,(unsigned)args[0],token+2);return;
    }
    stop("NSLog format",fmt);''')
    platform=replace(platform,'#include "display.hpp"','#include "display.hpp"\n#include <pthread.h>\n#include "hd.hpp"')
    platform=replace(platform,'"_glTexCoordPointer",glTexCoordPointer','"_glTexCoordPointer",texCoord07')
    platform=replace(platform,'"_glTexParameteri",glTexParameteri','"_glTexParameteri",hd06::parameter')
    platform=replace(platform,'    glTexImage2D(t,','    hd06::allocate(t,level,w,h,layout,type,ptr);\n    glTexImage2D(t,')
    bitmap=replace(bitmap,'    printf("glTexSubImage2D','    hd06::update(target,level,x,y,w,h,f,t,data);\n    printf("glTexSubImage2D')
    bitmap=replace(bitmap,'    P rgba=obtain(4*w*h);','    hd06::afterRequest(file,4*w*h);\n    P rgba=obtain(4*w*h);')
    bitmap=replace(bitmap,'    AImageDecoder_delete(decoder);','    if(pthread_equal(hd06::owner08,pthread_self()))scenery08::decoded(file,rgba,w,h);\n    AImageDecoder_delete(decoder);')
    bitmap=replace(bitmap,'    hd06::update(target,','    scenery08::upload(hd06::bound,level,x,y,w,h,f==GL_RGBA&&t==GL_UNSIGNED_BYTE?data:nullptr);\n    hd06::update(target,')
    platform=replace(platform,'    hd06::allocate(t,','    scenery08::store(hd06::bound,w,h);\n    hd06::allocate(t,')
    platform=replace(platform,'"_glViewport",glViewport','"_glViewport",viewport08')
    if diag and not avd:
        bitmap=replace(bitmap,'    hd06::afterRequest(file,4*w*h);','    auto first09=absoluteTime();hd06::afterRequest(file,4*w*h);')
        bitmap=replace(bitmap,'    AImageDecoder_delete(decoder);','    if(w*h>=32768)LOG("PNG09 %llu %llu %zu %zu",(unsigned long long)first09,(unsigned long long)absoluteTime(),w,h);\n    AImageDecoder_delete(decoder);')
    (out/'bitmap.hpp').write_text(bitmap)
    platform=platform.replace('printf("STOP','LOG("STOP')
    platform=replace(platform,'#include "meta.inc"','#include "android_log.hpp"\n#include "meta.inc"')
    (out/'platform.cpp').write_text(platform+'\n#include "bridge.hpp"\n')
def native():
    compose()
    target=out/'libgoo.so'
    run(ndk/'clang.exe','--target=aarch64-linux-android30','-fPIC','-shared','-fvisibility=hidden','-O2','-fno-exceptions','-fno-rtti',
        '-ffixed-x18','-fno-strict-aliasing','-Iwork','-Iwork/strict','-Iwork/strict/openal-soft-1.24.3/include','-Iv09/app','-Inative','-Wall','-Werror',
        *(['-DAVD','-Wno-unused-function'] if avd else []),*( ['-DLAB'] if diag else []),out/'platform.cpp','native/dispatch.S','native/image.S',
        '-Wl,--section-start=.wog=0x40000,--section-start=.wdata=0x15c000,-z,max-page-size=16384,-z,defs',
        '-Lwork/strict','-lopenal','-lOpenSLES','-llog','-landroid','-ljnigraphics','-lEGL','-lGLESv2' if avd else '-lGLESv1_CM','-lm','-lc++_static','-lc++abi','-Wl,--exclude-libs,ALL,--gc-sections','-o',target)
    data=target.read_bytes();guest=P('work/arm64').read_bytes()
    audit_placement(guest,data,macho(guest)[0],elf(data),['__TEXT','__DATA'],0x40000,16384)
    run(ndk/'llvm-readelf.exe','-l','-d','--dyn-syms',target,output=out/'elf.txt')
    if not diag and (b'Bench_observe' in data or b'input_to_swap' in data):raise ValueError('bench in release')
    if b'OBSERVE_FRAMES' in data or (not diag and b'glReadPixels' in data):raise ValueError('unexpected probe path')
def package():
    classes=out/'classes';classes.mkdir(exist_ok=True)
    for path in classes.rglob('*.class'):path.unlink()
    assets=out/'assets';assets.mkdir(exist_ok=True)
    shutil.copyfile(src/'hd-keys.tsv',assets/'hd-keys.tsv')
    (assets/'ipa.properties').write_text(f'version=1.6\nsize={ipa.stat().st_size}\nsha256={sha(ipa)}\n')
    manifest=json.loads(P('evidence/strict/bundle.json').read_text())
    with zipfile.ZipFile(ipa) as z:
        with (assets/'bundle.sha256').open('w') as f:
            for name,digest in sorted(manifest.items()):
                if '..' in name or not name.startswith(('res/','properties/')) or hashlib.sha256(z.read('Payload/wog.app/'+name)).hexdigest()!=digest:raise ValueError(name)
                print(digest,name,file=f)
    xml=(src/'AndroidManifest.xml').read_text()
    if diag:xml=xml.replace('package="org.worldofgoo.recomp"','package="org.worldofgoo.recomp.lab"').replace('<application ','<application android:debuggable="true" ').replace('Recomp"','Recomp LAB"')
    if diag:xml=xml.replace('</manifest>','<instrumentation android:name="org.worldofgoo.recomp.Bench" android:targetPackage="org.worldofgoo.recomp.lab"/></manifest>')
    (out/'AndroidManifest.xml').write_text(xml)
    sources=sorted(p for p in src.glob('*.java') if diag or p.name!='Bench.java')
    if avd:
        i=sources.index(src/'Bench.java')
        text=sources[i].read_text().replace('    Bundle args;', '    static native int count();static native boolean complete();\\n    Bundle args;'.replace('\\n','\n')).replace('n.get()','count()').replace('while(count()<limit&&','while(!complete()&&count()<limit&&').replace('finish(count()>=limit?', 'finish(complete()||count()>=limit?')
        sources[i]=out/'Bench.java'
        sources[i].write_text(text)
    if diag:
        # Application-scoped reverse landscape. No settings or lock changes.
        for i,p in enumerate(sources):
            if p.name not in ('Play.java','Launcher.java'):continue
            text=p.read_text(encoding='utf8')
            text=replace(text,'super.onCreate(saved);','''super.onCreate(saved);
        if(getIntent().getBooleanExtra("reverse",false))setRequestedOrientation(android.content.pm.ActivityInfo.SCREEN_ORIENTATION_REVERSE_LANDSCAPE);''')
            if p.name=='Play.java':
                text=replace(text,'new File(getFilesDir(),"preserve-frame-08").isFile()','getIntent().getBooleanExtra("protect",false)')
                text=replace(text,'    native void boot(', '    native void phase09(boolean early);\n    native void boot(')
                text=replace(text,'canvas=logicalWidth(w,height,','phase09(getIntent().getBooleanExtra("early",false));prefetch=!getIntent().getBooleanExtra("cold",false);canvas=logicalWidth(w,height,')
                text=replace(text,'pending[free]=task;','android.util.Log.i("GooNative","REQUEST09 key="+k+" n="+size);pending[free]=task;')
                text=replace(text,'try{return task.get();}', 'try{android.util.Log.i("GooNative","READ09 key="+index+" ready="+task.isDone());return task.get();}')
            if p.name=='Launcher.java':
                text=replace(text,'new Intent(this,Play.class)','new Intent(this,Play.class).putExtra("early",getIntent().getBooleanExtra("benchEarly",false)).putExtra("protect",getIntent().getBooleanExtra("benchProtect",false)).putExtra("cold",getIntent().getBooleanExtra("benchCold",false)).putExtra("reverse",getIntent().getBooleanExtra("reverse",false))')
            sources[i]=out/p.name
            sources[i].write_text(text,encoding='utf8')
    if diag and not avd:
        # The device LAB accepts only fresh, bounded host heartbeats. A launch by hand
        # without a current measurement lease expires without changing the game domain.
        sources.append(P('qualification05/LabLease.java'))
        for name in ['Play.java','Launcher.java']:
            p=out/name
            s=p.read_text(encoding='utf8')
            s=replace(s,'super.onCreate(saved);',"""super.onCreate(saved);
        LabLease.watch(new File(getFilesDir(),"measure09.lease"),android.os.SystemClock::elapsedRealtime,()->android.os.Process.killProcess(android.os.Process.myPid()));""")
            if name=='Launcher.java':
                s=replace(s,'if(remove)store.remove();',"""if(!remove&&uri==null&&getIntent().getBooleanExtra("benchImport",false)){
                        try(InputStream stream=Files.newInputStream(base.resolve("atelier09.zip"))){store.install(stream);}
                    }
                    if(remove)store.remove();""")
                s=replace(s,'installed=ok;cached=has;busy=false;',"""installed=ok;cached=has;busy=false;
                if(ready&&getIntent().getBooleanExtra("benchRun",false)){
                    boolean use=getIntent().getBooleanExtra("benchHD",false);
                    getIntent().removeExtra("benchRun");
                    if(!use||installed)play.postDelayed(()->{
                        File beat=new File(getFilesDir(),"measure09.lease");
                        long age=System.currentTimeMillis()-beat.lastModified();
                        if(age>=0&&age<3000&&hasWindowFocus()&&!busy&&ready&&!isFinishing())play.performClick();
                    },750);
                }""")
                s=s.replace('installed&&hd.isChecked()', 'installed&&getIntent().getBooleanExtra("benchHD",hd.isChecked())').replace('Extra("wide",wide.isChecked())','Extra("wide",getIntent().getBooleanExtra("benchWide",wide.isChecked()))').replace('Extra("fast",fast.isChecked())','Extra("fast",getIntent().getBooleanExtra("benchFast",fast.isChecked()))')
            else:
                s=replace(s,'File docs=new File(getFilesDir(),"original-105");','File docs=new File(new File(getFilesDir(),"measure09"),"original-105");')
                s=replace(s,'!docs.mkdir()', '!docs.mkdirs()')
            p.write_text(s,encoding='utf8')
        p=out/'Bench.java'
        p.write_text(replace((src/'Bench.java').read_text(),'Context ctx=getTargetContext();','Context ctx=getTargetContext(); LabLease.watch(new File(ctx.getFilesDir(),"measure09.lease"),SystemClock::elapsedRealtime,()->android.os.Process.killProcess(android.os.Process.myPid()));'),encoding='utf8')
        sources[sources.index(src/'Bench.java')]=p
    if avd:
        # Exercise the UI-thread return into JNI even on a context-less Bench Activity.
        p=out/'Play.java'
        text=p.read_text(encoding="utf8")
        text=replace(text,'public void recover(){runOnUiThread(()->{setResult(RESULT_FIRST_USER);finish();});}',"""public void recover(){runOnUiThread(()->{
            if(getBaseContext()==null){
                state(false,true,true);surface(null);
                android.util.Log.i("GooNative","LAB UI reentry after teardown OK");return;
            }
            setResult(RESULT_FIRST_USER);finish();
        });}""")
        p.write_text(text,encoding="utf8")
    run(jdk/'javac.exe','-encoding','UTF-8','--release','11','-classpath',jar,'-d',classes,'android/IpaVerifier.java','android/LauncherText.java',*sources)
    java('d8','--release','--min-api','30','--lib',jar,'--output',out,*sorted(classes.rglob('*.class')))
    draw=out/'res/drawable';draw.mkdir(parents=True,exist_ok=True)
    shutil.copyfile(src/'icon.xml',draw/'icon.xml')
    res=out/'res'
    for sub in ['xml','values','values-fr']:(res/sub).mkdir(exist_ok=True)
    for suf,title in [('', 'Framing'),('-fr','Cadrage')]:
        (res/('values'+suf)/'text.xml').write_text('<resources><string name="frame">'+title+'</string></resources>')
    packageName='org.worldofgoo.recomp'+('.lab' if diag else '')
    (res/'xml/shortcuts.xml').write_text('<shortcuts xmlns:android="http://schemas.android.com/apk/res/android"><shortcut android:shortcutId="framing" android:shortcutShortLabel="@string/frame" android:icon="@drawable/icon"><intent android:action="android.intent.action.VIEW" android:targetPackage="'+packageName+'" android:targetClass="org.worldofgoo.recomp.Framing"/></shortcut></shortcuts>')
    run(bt/'aapt2.exe','compile' ,'--dir',out/'res','-o',out/'res.zip')
    run(bt/'aapt2.exe','link','-I',jar,'--manifest',out/'AndroidManifest.xml','-A',assets,'-o',out/'base.apk',out/'res.zip')
    with zipfile.ZipFile(out/'base.apk') as base,zipfile.ZipFile(out/'raw.apk','w') as z:
        for i in base.infolist():
            z.writestr(zipfile.ZipInfo(i.filename,(2026,1,1,0,0,0)),base.read(i),compress_type=i.compress_type)
        for p in [out/'classes.dex',out/'libgoo.so',P('work/strict/libopenal.so')]:
            name=('lib/arm64-v8a/' if p.suffix=='.so' else '')+p.name
            z.writestr(zipfile.ZipInfo(name,(2026,1,1,0,0,0)),p.read_bytes())
    aligned=out/'aligned.apk'
    run(bt/'zipalign.exe','-f','-P','16','4',out/'raw.apk',aligned)
    key=P('.private/local.p12')
    env=dict(os.environ,WOG_PASS=P('.private/signing.pass').read_text().strip())
    apk=out/'WorldOfGoo-Recomp-0.9-arm64.apk'
    java('apksigner','sign','--ks',key,'--ks-pass','env:WOG_PASS','--v4-signing-enabled','false','--out',apk,aligned,env=env)
    java('apksigner','verify','--verbose','--print-certs',apk,output=out/'signature.txt')
    if 'certificate SHA-256 digest: 604286e436c68a308a8024ab0638e44e3ea6cbb7fc62f264b4a1fcd8b29d0ffb' not in (out/'signature.txt').read_text():raise ValueError('certificate')
    run(bt/'zipalign.exe','-c','-P','16','4',apk)
    paths=[P('v09/build09.py'),*sources,*sorted(p for p in src.glob('*.*') if diag or p.name!='Bench.java'),*sorted(out.glob('*.hpp')),*sorted(out.glob('*.cpp')),out/'libgoo.so',out/'classes.dex',apk,P('android/IpaVerifier.java'),P('android/LauncherText.java'),P('evidence/strict/build.json'),P('evidence/strict/bundle.json'),ipa]
    (out/'build.json').write_text(json.dumps({p.as_posix():sha(p) for p in paths},indent=2))
    print(apk,sha(apk))
native()
if '--native' not in sys.argv:package()
