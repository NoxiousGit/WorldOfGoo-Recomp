// Standalone Android PIE. Probe UIKit startup using a pinned nib, real resource files
// and an explicit ABI fixture. No UI renderer, simulation callback or scene selector.
#include "runtime.cpp"
#include "meta.inc"
#include "files.inc"
#include <errno.h>
#include <limits.h>
#include <sys/stat.h>
#include <fcntl.h>

static constexpr int unavailable=78;
[[noreturn]] static void stop(const char *why,const char *name=""){
    printf("STOP %s %s\n",why,name);
    _Exit(unavailable);
}
static bool eq(const char*a,const char*b){return a&&b&&!strcmp(a,b);}
extern "C" void sendMessage();
struct Bounds {double x,y,w,h;};
static Bounds screen;
struct Obj {P isa; int refs;const char *text;P first;};
static Obj poolClass,bundleClass,prefsClass,constantClass,appClass,windowClass,controllerClass,baseClass;
static thread_local Obj pool;
static Obj bundle,prefs,app,window,lang,langs,documentPath,paths,bundlePath;
static char root[PATH_MAX],docs[PATH_MAX];
static P delegate;
static double cfABI;
static bool registry[sizeof(classes)/sizeof(*classes)];
static P readPair(P cls,const void *image,const void *info){
    if(image!=guest||info)stop("class image");
    for(const auto &c:classes)if(guest+c.slot==cls){
        if(at<P>(cls,0)==nullptr||at<P>(cls,32)==nullptr)stop("class metadata");
        bool &seen=registry[&c-classes];
        if(seen)stop("class already registered",c.name);
        seen=true;return cls;
    }
    stop("unlisted class");
}
static P instance(int id){
    for(auto &it:objects)if(it.id==id){
        if(eq(it.name,"IBFilesOwner"))return (P)&app;
        if(eq(it.name,"IBFirstResponder"))stop("first responder not implemented");
        if(eq(it.name,"UIWindow"))return (P)&window;
        for(auto &c:classes)if(eq(it.name,c.name)&&registry[&c-classes]&&c.bytes>=8){
            P p=obtain(c.bytes);at<P>(p,0)=guest+c.slot;
            printf("instantiate %s bytes=%u\n",it.name,c.bytes);
            return p;
        }
    }
    stop("nib object");
}
struct Owner {P p;int refs;};
static Owner owners[64];
static void retain(P p){
    if(!p)return;
    if(p==(P)&window){++window.refs;return;}
    for(auto &o:owners)if(o.p==p){++o.refs;return;}
    stop("retain unknown object");
}
static void property(P self,const char *sel,P value,long offset){
    for(auto &field:ivars)if(at<P>(self,0)==guest+field.slot&&offset==field.size){
        if(offset%8||offset<8||size_t(offset+8)>checked(self)->bytes)stop("bad ivar",sel);
        P &dest=at<P>(self,offset);
        if(dest==value)return;
        if(dest)stop("reassignment",sel);
        retain(value);dest=value;printf("property %s offset=%ld\n",sel,offset);return;
    }
    stop("unknown ivar",sel);
}
struct Deferred {P value;void (*release)(P);};
static thread_local Deferred deferred[8192];
static thread_local unsigned pending;
static P autorelease(P p,void (*release)(P)){
    if(!pool.refs||pending==8192)stop("autorelease capacity");
    deferred[pending++]={p,release};return p;
}
static void drain(unsigned first){
    while(pending>first){auto item=deferred[--pending];item.release(item.value);}
}
static P allocPool(P self,const char*){
    if(self!=(P)&poolClass||pool.refs)stop("nested pool");
    pool={(P)&poolClass,1,nullptr,nullptr};return (P)&pool;
}
static P initPool(P self,const char*){return self;}
static void releasePool(P self,const char*){
    if(self!=(P)&pool||pool.refs!=1)stop("unbalanced pool");
    printf("pool release objects=%u\n",pending);
    drain(0);pool.refs=0;
}
static void setDelegate(P,const char*,P value){delegate=value;}
static Bounds bounds(P,const char*){return screen;}
static P mainBundle(P,const char*){return (P)&bundle;}
static P resourcePath(P,const char*){return (P)&bundlePath;}
static P standardDefaults(P,const char*){return (P)&prefs;}
static P objectAt(P self,const char*,size_t index){
    if(index)stop("array bounds");
    return ((Obj*)self)->first;
}
static P directories(unsigned long dir,unsigned long domain,bool expand){
    printf("NSSearchPath dir=%lu domain=%lu expand=%d\n",dir,domain,int(expand));
    if(dir!=9||domain!=1||!expand)stop("search domain");
    return (P)&paths;
}
static bool constant(P p){
    uintptr_t o=(uintptr_t)p-(uintptr_t)guest;
    return o>=0x124898&&o<0x124f78&&(o-0x124898)%32==0&&at<P>(p,0)==(P)&constantClass;
}
static thread_local Obj stringObjects[2048];
static thread_local unsigned nextString;
static const char *value(P p){
    if(constant(p)){
        if(at<unsigned>(p,8)!=0x7c8)stop("CFString encoding");
        auto s=at<const char*>(p,16);
        if(strlen(s)!=at<size_t>(p,24))stop("CFString length");
        return s;
    }
    if(p==(P)&bundlePath||p==(P)&documentPath||p==(P)&lang)return ((Obj*)p)->text;
    for(auto &s:stringObjects)if((P)&s==p&&s.text)return s.text;
    stop("unrecognized string");
}
static void releaseText(P,const char*);
static void drainText(P p){releaseText(p,"release");}
static P stringObject(const char *s,bool automatic=true){
    if(!pool.refs||!s)stop("string pool");
    unsigned tries=0;
    while(stringObjects[nextString].refs){
        if(++tries==2048)stop("string pool capacity");
        nextString=(nextString+1)%2048;
    }
    auto &o=stringObjects[nextString];
    nextString=(nextString+1)%2048;
    P str=obtain(strlen(s)+1);memcpy(str,s,strlen(s)+1);
    o={(P)&constantClass,1,(char*)str,nullptr};return automatic?autorelease((P)&o,drainText):(P)&o;
}
static const char *utf8(P self,const char*){
    auto s=value(self);printf("UTF8 %s\n",s);return s;
}
static bool equalStrings(P self,const char*,P other){return other&&eq(value(self),value(other));}
#include "defaults.hpp"
static P objectForKey(P,const char*,P key){
    const char *s=value(key);
    printf("preference read %s\n",s);
    if(eq(s,"AppleLanguages"))return (P)&langs;
    return readDefault(s);
}
static void allowResource(const char *s){
    if(!s||!*s||strstr(s,"..")||strchr(s,'\\'))stop("unsafe resource");
    if(*s=='/'&&(strncmp(s,root,strlen(root))||s[strlen(root)]!='/'))stop("outside bundle");
}
static P locate(P,const char*,P key,P type,P dir){
    char file[PATH_MAX];
    int n=snprintf(file,sizeof file,"%s/%s%s%s%s%s",root,dir?value(dir):"",dir?"/":"",
                     value(key),type?".":"",type?value(type):"");
    if(n<0||n>=(int)sizeof file)stop("resource path");
    allowResource(file);
    struct stat st;
    if(stat(file,&st)||!S_ISREG(st.st_mode)){
        if(errno!=ENOENT)stop("resource access",file);
        for(auto *p:fileNames)if(!strcasecmp(p,file+strlen(root)+1))stop("resource not staged",file);
        printf("bundle missing %s\n",file);return nullptr;
    }
    printf("bundle path %s\n",file);
    return stringObject(file);
}
static int changeDir(const char *s){
    if(!eq(s,root))stop("directory",s);
    if(chdir(s))stop("chdir",s);
    printf("chdir %s\n",s);return 0;
}
static FILE *openFile(const char *s,const char *mode){
    allowResource(s);
    if(!eq(mode,"rb")&&!eq(mode,"r"))stop("non-read mode",mode);
    char resolved[PATH_MAX];
    if(!realpath(s,resolved)){
        if(errno!=ENOENT)stop("resource filesystem error",s);
        const char *rel=s[0]=='/'?s+strlen(root)+1:s;
        if(strstr(rel,"//")||strstr(rel,"./"))stop("noncanonical resource",s);
        for(auto *name:fileNames)if(!strcasecmp(name,rel))stop("unstaged fopen",s);
        printf("fopen ENOENT confirmed by IPA %s\n",rel);
        errno=ENOENT;return nullptr;
    }
    allowResource(resolved);
    printf("fopen %s %s\n",s,mode);
    return fopen(resolved,mode);
}
static size_t readFile(void *dst,size_t n,size_t count,FILE *f){
    size_t got=fread(dst,n,count,f);printf("fread size=%zu count=%zu got=%zu\n",n,count,got);
    return got;
}
static Obj deviceClass,device,screenClass,display,stringClass;
static long idiom;
static double density;
static P currentDevice(P,const char*){return (P)&device;}
static P mainScreen(P,const char*){return (P)&display;}
static long uiIdiom(P,const char*){return idiom;}
static double scale(P,const char*){return density;}
static bool responds(P self,const char*,const char *s){
    
    if(self==(P)&device&&eq(s,"userInterfaceIdiom"))return true;
    if(self==(P)&display&&(eq(s,"scale")||eq(s,"bounds")))return true;
    stop("capability not qualified",s);
}
static unsigned long defaultEncoding(P,const char*){return 4;}
static const char *encoded(P self,const char *s,unsigned long code){
    if(code!=4)stop("unsupported string encoding");
    return utf8(self,s);
}
static P strptr(P p){return p[23]&128?at<P>(p,0):p;}
static size_t strsize(P p){return p[23]&128?at<size_t>(p,8):p[23];}
static size_t strspace(P p){return p[23]&128?(at<size_t>(p,16)&~(1ull<<63)):23;}
static void setsize(P p,size_t n){
    strptr(p)[n]=0;
    if(p[23]&128)at<size_t>(p,8)=n;else p[23]=n;
}
static P setText(P p,const char *s){
    size_t n=strlen(s);
    if(n<strspace(p)){
        memmove(strptr(p),s,n);setsize(p,n);
    }else{
        alignas(8) byte tmp[24];initString(tmp,(P)s,n);
        destroyString(p);memcpy(p,tmp,24);
    }
    return p;
}
static P appendBytes(P p,const char *s,size_t n){
    size_t cur=strsize(p);
    if(cur>32*1024*1024||n>32*1024*1024-cur)stop("string limit");
    if(cur+n>=strspace(p)){
        size_t cap=(cur+n+16)&~size_t(15);
        P v=obtain(cap);
        memcpy(v,strptr(p),cur);memcpy(v+cur,s,n);
        destroyString(p);at<P>(p,0)=v;at<size_t>(p,16)=cap|(1ull<<63);
    }else memmove(strptr(p)+cur,s,n);
    setsize(p,cur+n);return p;
}
static P appendText(P p,const char *s){return appendBytes(p,s,strlen(s));}
static void pushChar(P p,char c){appendBytes(p,&c,1);}
static int compareText(P p,const char *s){
    size_t a=strsize(p),b=strlen(s);int v=memcmp(strptr(p),s,a<b?a:b);
    return v?v:((a>b)-(a<b));
}
static int formatApple(char*,size_t,const char*,const uintptr_t*);
extern "C" void appleSnprintf(),appleInitFormat();
extern "C" int formatBuffer(char *dest,size_t cap,const char *fmt,const uintptr_t *args){
    printf("snprintf format=%s\n",fmt);
    if(eq(fmt,"%ls"))return snprintf(dest,cap,"%ls",(const wchar_t*)args[0]);
    return formatApple(dest,cap,fmt,args);
}
static P stringAlloc(P,const char*){return stringObject("",false);}
static P fromUTF8(P,const char*,const char *s){return stringObject(s);}
extern "C" P formatObject(P self,const char*,P format,const uintptr_t *args){
    const char *f=value(format);printf("NSString format=%s\n",f);
    if(!eq(f,"%@/%s"))stop("unsupported variadic NSString",f);
    char buf[PATH_MAX];
    int n=snprintf(buf,sizeof buf,"%s/%s",value((P)args[0]),(const char*)args[1]);
    if(n<0||n>=int(sizeof buf))stop("format length");
    if(self==(P)&stringClass)return stringObject(buf);
    Obj &o=*(Obj*)self;
    discard((P)o.text);
    o.text=(const char*)obtain(n+1);
    memcpy((P)o.text,buf,n+1);
    return self;
}
static char *copyC(char *dst,const char *src){
    HeapGuard lock;
    for(auto *c=head;c;c=c->next)if(dst==(char*)(c+1)){
        size_t n=strlen(src);
        if(n>c->bytes)stop("string copy exceeds allocation");
        if(n==c->bytes)puts("using allocator terminator reserve");
        memcpy(dst,src,n+1);return dst;
    }
    stop("unqualified strcpy destination");
}
static uintptr_t nilWord(P,const char*){return 0;}
extern "C" void applePrintf(),appleLog();
extern "C" int appleVprintf(const char *fmt,const uintptr_t *args){
    if(!strchr(fmt,'%'))return printf("%s",fmt);
    if(eq(fmt,"resized from %dx%d to %dx%d\n"))return printf("resized from %dx%d to %dx%d\n",(int)args[0],(int)args[1],(int)args[2],(int)args[3]);
    if(eq(fmt,"[t=%0.2f] ")){double d;memcpy(&d,args,8);return printf("[t=%0.2f] ",d);}
    if(eq(fmt,"%s = %s\n"))return printf("%s = %s\n",(const char*)args[0],(const char*)args[1]);
    if(eq(fmt,"%s\n"))return printf("%s\n",(const char*)args[0]);
    char tmp[4096];int n=formatApple(tmp,sizeof tmp,fmt,args);
    if(n<0||n>=int(sizeof tmp))stop("log size");
    return printf("%s",tmp);
}
extern "C" void logCF(P obj,const uintptr_t *args){
    const char *fmt=value(obj);
    if(!strchr(fmt,'%')){printf("NSLog %s\n",fmt);return;}
    auto token=strstr(fmt,"%i");if(!token)token=strstr(fmt,"%d");
    if(token&&!strchr(token+2,'%')&&strchr(fmt,'%')==token){
        printf("NSLog %.*s%i%s\n",int(token-fmt),fmt,(int)args[0],token+2);return;
    }
    stop("NSLog format",fmt);
}
// Only the C-locale ASCII runetype array is used on this path.
static struct Rune {byte prefix[0x3c];uint32_t type[256];} ascii;
static void initLocale(){
    for(unsigned i=0;i<128;++i){
        unsigned c=0;
        if(i>='0'&&i<='9')c=0x400|0x10000|(i-'0');
        if(i>='a'&&i<='z')c=0x100|0x1000;
        if(i>='A'&&i<='Z')c=0x100|0x8000;
        if(i<32||i==127)c|=0x200;
        if(i>=33&&i<=126)c|=0x800;
        if(i>=32&&i<=126)c|=0x40000;
        if(i==32||(i>=9&&i<=13))c|=0x4000;
        if(i==32||i==9)c|=0x20000;
        if(i>='a'&&i<='f')c|=0x10000|(i-'a'+10);
        if(i>='A'&&i<='F')c|=0x10000|(i-'A'+10);
        if((c&0x800)&&!(c&0x500))c|=0x2000;
        ascii.type[i]=c;
    }
}
static int toLower(int c){if(c>255||c< -1)stop("case mapping outside byte locale");return c>=65&&c<=90?c+32:c;}
static unsigned maskRune(int c,unsigned mask){if(c< -128||c>255)stop("classification outside byte locale");
    if(c<0||c>127){static thread_local bool reported;if(!reported)printf("C locale high byte c=%d mask=%x caller=+%lx\n",c,mask,(uintptr_t)__builtin_return_address(0)-(uintptr_t)guest-4);reported=true;return 0;}
    return ascii.type[c]&mask;}
#include "display.hpp"
// The shell diagnostic has no audio session backend. Report the OSStatus for
// an unimplemented operation. OpenAL itself has an independent provider.
static int audioSession(P a,P b,P c,P d){
    if(a||b||c||d)stop("audio callbacks not supported");
    puts("UNAVAILABLE AudioSessionInitialize unimpErr=-4");return -4;
}

static void texImage(GLenum t,GLint level,GLint format,GLsizei w,GLsizei h,GLint border,GLenum layout,GLenum type,const void *ptr){
    glTexImage2D(t,level,format,w,h,border,layout,type,ptr);
    if(glGetError()!=GL_NO_ERROR)stop("texture allocation");
    printf("glTexImage2D %dx%d format=%x pixels=%s\n",w,h,format,ptr?"provided":"null");
}
static P mainView,rootController;
static void setView(P self,const char*,P v){
    if(v!=view.owner||mainView)stop("unexpected view assignment");
    retain(v);mainView=v;rootController=self;
}
static void setRoot(P,const char*,P ctrl){
    if(ctrl!=rootController||!mainView||window.first)stop("unexpected root assignment");
    retain(ctrl);window.first=ctrl;
    puts("UIWindow root controller attached offscreen");
}
static Obj linkClass;
static P findClass(P name){
    auto n=value(name);
    for(auto &c:classes)if(eq(c.name,n)&&registry[&c-classes])return guest+c.slot;
    if(eq(n,"CADisplayLink"))return (P)&linkClass;
    if(eq(n,"GKLocalPlayer")){printf("UNAVAILABLE NSClassFromString %s nil\n",n);return nullptr;}
    stop("unqualified class",n);
}
#include <pthread.h>
static pthread_mutex_t monitor=PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP;
static P monitorObject;
static int enter(P self){
    if(!self||pthread_mutex_lock(&monitor))stop("monitor enter");
    if(monitorObject&&monitorObject!=self)stop("additional monitor");
    monitorObject=self;
    return 0;
}
static int leave(P self){
    if(!self||self!=monitorObject||pthread_mutex_unlock(&monitor))stop("monitor exit");
    return 0;
}
static Obj arrayClass,mutableStringClass;
static P collectionAlloc(P cls,const char*){
    P object=obtain(sizeof(Obj));at<P>(object,0)=cls;return object;
}
static P reserve(P self,const char*,size_t count){
    auto &o=*(Obj*)self;
    if(o.first||count>4096)stop("initial capacity");
    o.first=obtain(o.isa==(P)&arrayClass?count*sizeof(P):count+1);
    o.refs=1;return self;
}
static Obj localeClass,localeObj,countryKey;
static Obj *localeKey=&countryKey;
static const char *region;
static P currentLocale(P,const char*){return (P)&localeObj;}
static P localeValue(P,const char*,P key){
    if(key!=(P)localeKey)stop("locale key");
    return stringObject(region);
}
static uint64_t absoluteTime(){
    timespec ts;
    if(clock_gettime(CLOCK_MONOTONIC,&ts))stop("monotonic clock");
    return uint64_t(ts.tv_sec)*1000000000+ts.tv_nsec;
}
static int timeBase(uint32_t *info){info[0]=1;info[1]=1;return 0;}
static void initReserved(P dest,const byte *src,size_t n,size_t reserve){
    if(reserve<n||reserve>=32*1024*1024)stop("string reserve");
    if(reserve<23){initString(dest,src,n);return;}
    size_t cap=(reserve+16)&~size_t(15);
    P p=obtain(cap);
    if(n)memcpy(p,src,n);
    at<P>(dest,0)=p;
    at<size_t>(dest,8)=n;
    at<size_t>(dest,16)=cap|(1ull<<63);
}
static P substring(P dest,P src,size_t pos,size_t count,P){
    size_t n=strsize(src);
    if(pos>n)stop("substr range exception");
    initString(dest,strptr(src)+pos,count>n-pos?n-pos:count);
    return dest;
}
static size_t findChar(P src,byte c,size_t pos){
    for(size_t i=pos;i<strsize(src);++i)if(strptr(src)[i]==c)return i;
    return SIZE_MAX;
}
static size_t rfindChar(P src,byte c,size_t pos){
    size_t end=strsize(src);if(pos<end)end=pos+1;
    while(end){--end;if(strptr(src)[end]==c)return end;}
    return SIZE_MAX;
}
static void initFill(P dest,size_t n,byte c){
    initReserved(dest,nullptr,0,n);memset(strptr(dest),c,n);setsize(dest,n);
}
static void resizeText(P dest,size_t n,byte c){
    size_t old=strsize(dest);
    if(n>=strspace(dest)){
        alignas(8) byte tmp[24];
        initReserved(tmp,strptr(dest),old,n);
        destroyString(dest);memcpy(dest,tmp,24);
    }
    if(n>old)memset(strptr(dest)+old,c,n-old);
    setsize(dest,n);
}
static Obj fileManagerClass,manager,imageClass;
static P fileManager(P,const char*){return (P)&manager;}
static bool present(const char *file){
    allowResource(file);
    auto *rel=file[0]=='/'?file+strlen(root)+1:file;
    for(auto *s:fileNames)if(eq(s,rel))return true;
    return false;
}
static bool existsAt(P,const char*,P path){
    const char *file=value(path);
    bool exists=present(file);
    printf("IPA fileExists %s %d\n",file,exists);return exists;
}
#include "bitmap.hpp"

static double cfNow(){
    timespec ts;
    if(clock_gettime(CLOCK_REALTIME,&ts))stop("realtime clock");
    return double(ts.tv_sec-978307200)+ts.tv_nsec*1e-9;
}
static int formatApple(char *dest,size_t cap,const char *fmt,const uintptr_t *stack){
    // Apple: unnamed scalars in eight-byte slots. AAPCS64: both register areas exhausted.
    struct StackOnly {const uintptr_t *next;void *gp,*fp;int gi,fi;};
    static_assert(sizeof(va_list)==sizeof(StackOnly));
    if(!fmt||!stack||((uintptr_t)stack&7))stop("bad argument list");
    for(const char *p=fmt;*p;++p)if(*p=='%'){
        ++p;if(*p=='%')continue;
        while(*p&&strchr("+-#0 .123456789",*p))++p;
        if(*p=='l'){++p;if(*p=='l')++p;}
        if(!*p||!strchr("csuidoxXfFeEgG",*p))stop("unsupported scalar format",fmt);
    }
    StackOnly src={stack,nullptr,nullptr,0,0};va_list args;
    memcpy(&args,&src,sizeof args);int r=vsnprintf(dest,cap,fmt,args);va_end(args);return r;
}

#include "events.hpp"
extern "C" int onceAcquire(uint64_t*) asm("__cxa_guard_acquire");
extern "C" void onceRelease(uint64_t*) asm("__cxa_guard_release");
extern "C" void onceAbort(uint64_t*) asm("__cxa_guard_abort");
static Obj urlClass;
static const char *urlValue(P url){
    auto &o=*(Obj*)url;
    if(o.isa!=(P)&urlClass||!o.text||o.refs!=1)stop("URL ownership");
    return o.text;
}
#include "audio.hpp"
#include "player.hpp"
static P initUTF8(P self,const char*,const char *s){
    Obj &o=*(Obj*)self;
    if(o.refs!=1||!o.text||*o.text)stop("string init");
    discard((P)o.text);
    P buf=obtain(strlen(s)+1);memcpy(buf,s,strlen(s)+1);
    o.text=(const char*)buf;
    return self;
}
static void releaseText(P self,const char*){
    for(auto &s:stringObjects)if((P)&s==self&&s.refs==1){
        discard((P)s.text);s={};return;
    }
    stop("unqualified release");
}
static P newURL(P,const char*){
    Obj *o=(Obj*)obtain(sizeof(Obj));
    *o={(P)&urlClass,1,(const char*)obtain(1),nullptr};return (P)o;
}
static void releaseURL(P p,const char*){discard((P)urlValue(p));discard(p);}
static P urlPath(P self,const char *sel,P path){
    const char *s=value(path);allowResource(s);return initUTF8(self,sel,s);
}
struct WidePair {double s,c;};
static WidePair sincosWide(double a){return {sin(a),cos(a)};}
static void pattern16(P dst,const byte *pattern,size_t count){
    byte block[16];memcpy(block,pattern,16);
    for(size_t i=0;i<count;i++)dst[i]=block[i%16];
}

static bool playerPlaying(P obj,const char*){
    SLuint32 state;
    auto play=((Player*)obj)->play;
    slcheck((*play)->GetPlayState(play,&state),"query play state");
    return state==SL_PLAYSTATE_PLAYING;
}

extern "C" uintptr_t lookup(P self,const char *sel,uintptr_t lr){
    if(!sel)stop("missing selector");
    static thread_local unsigned char seen[0x11c000/32];
    uintptr_t address=lr-(uintptr_t)guest;
    bool trace=true;
    if(address>=4&&address<0x11c000){
        auto &b=seen[address/32];unsigned bit=1u<<((address/4)%8);
        trace=!(b&bit);b|=bit;
        if(trace)printf("msg %s from=+%lx\n",sel,address-4);
    }else if(!eq(sel,"tickMainLoop:"))printf("msg %s from=host\n",sel);
    else trace=(callbacks==0);
    if(!self&&(eq(sel,"length")||eq(sel,"bytes")))return (uintptr_t)nilWord;
    if(!self&&eq(sel,"localPlayer")&&lr==(uintptr_t)guest+0x758b0){
        // Weak GameKit class +127908 is absent. The guest tests x0 at +758b4.
        if(trace)puts("nil message localPlayer on absent weak class");
        return (uintptr_t)nilWord;
    }
    if(!self)stop("unqualified nil receiver",sel);
    for(auto &c:classes){
        bool type=self==guest+c.slot;
        if((type||at<P>(self,0)==guest+c.slot)&&registry[&c-classes]){
            for(auto &m:methods)if(m.slot==c.slot&&type==m.type&&eq(m.sel,sel)){
                if(trace)printf("IMP %c[%s %s] +%x %s\n",type?'+':'-',c.name,sel,m.imp,m.encoding);
                return (uintptr_t)(guest+m.imp);
            }
        }
    }
#define RESP(obj,name,imp) if(self==(P)&obj&&eq(sel,name))return (uintptr_t)imp
    RESP(poolClass,"alloc",allocPool);
    RESP(pool,"init",initPool); RESP(pool,"release",releasePool);
    RESP(app,"setDelegate:",setDelegate);
    RESP(app,"setIdleTimerDisabled:",idleMode);
    RESP(window,"bounds",bounds);
    RESP(bundleClass,"mainBundle",mainBundle);
    RESP(bundle,"resourcePath",resourcePath);
    RESP(bundle,"pathForResource:ofType:inDirectory:",locate);
    RESP(prefsClass,"standardUserDefaults",standardDefaults);
    RESP(prefs,"objectForKey:",objectForKey);
    RESP(paths,"objectAtIndex:",objectAt);
    RESP(langs,"objectAtIndex:",objectAt);
    if(constant(self)||at<P>(self,0)==(P)&constantClass){
        if(eq(sel,"cStringUsingEncoding:"))return (uintptr_t)encoded;
        if(eq(sel,"initWithFormat:"))return (uintptr_t)appleInitFormat;
        if(eq(sel,"compare:options:"))return (uintptr_t)numericCompare;
        if(eq(sel,"initWithUTF8String:"))return (uintptr_t)initUTF8;
        if(eq(sel,"release"))return (uintptr_t)releaseText;
        if(eq(sel,"UTF8String"))return (uintptr_t)utf8;
        if(eq(sel,"isEqualToString:"))return (uintptr_t)equalStrings;
    }
    RESP(deviceClass,"currentDevice",currentDevice);
    RESP(device,"respondsToSelector:",responds);
    RESP(device,"userInterfaceIdiom",uiIdiom);
    RESP(screenClass,"mainScreen",mainScreen);
    RESP(display,"bounds",bounds); RESP(display,"scale",scale);
    RESP(display,"respondsToSelector:",responds);
    RESP(stringClass,"defaultCStringEncoding",defaultEncoding);

    RESP(stringClass,"alloc",stringAlloc);
    RESP(stringClass,"stringWithUTF8String:",fromUTF8);



    RESP(layerClass,"class",identity);
    RESP(layer,"setOpaque:",opaque);
    RESP(layer,"setDrawableProperties:",drawable);
    RESP(dictClass,"dictionaryWithObjectsAndKeys:",appleDictionary);
    RESP(numberClass,"numberWithBool:",boxBool);
    RESP(glClass,"alloc",glAlloc);
    RESP(context,"initWithAPI:",glInit);
    RESP(glClass,"setCurrentContext:",current);
    RESP(device,"systemVersion",osVersion);
    if(self==view.owner){
        if(eq(sel,"setMultipleTouchEnabled:"))return (uintptr_t)enableTouch;
        if(eq(sel,"layer"))return (uintptr_t)layerOf;
    }
    if((asClass(self,"GameCenterMgr")||asClass(self,"IPhoneEAGLView")||asClass(self,"IPhoneEAGLViewSettings"))&&eq(sel,"alloc"))return (uintptr_t)allocated;
    if(asClass(at<P>(self,0),"IPhoneEAGLViewSettings")&&eq(sel,"init"))return (uintptr_t)identity;
    RESP(window,"setRootViewController:",setRoot);
    RESP(arrayClass,"alloc",collectionAlloc);
    RESP(mutableStringClass,"alloc",collectionAlloc);
    if(eq(sel,"initWithCapacity:")&&(at<P>(self,0)==(P)&arrayClass||at<P>(self,0)==(P)&mutableStringClass))return (uintptr_t)reserve;
    if(eq(sel,"setView:")&&asClass(at<P>(self,0),"wogViewController"))return (uintptr_t)setView;
    RESP(localeClass,"currentLocale",currentLocale);
    RESP(localeObj,"objectForKey:",localeValue);

    RESP(fileManagerClass,"defaultManager",fileManager);
    RESP(manager,"fileExistsAtPath:",existsAt);
    RESP(imageClass,"imageWithContentsOfFile:",loadImage);
    RESP(stringClass,"stringWithFormat:",appleInitFormat);
    if(eq(sel,"CGImage")&&at<P>(self,0)==(P)&imageClass)return (uintptr_t)identity;


    RESP(linkClass,"displayLinkWithTarget:selector:",newLink);
    RESP(displayLink,"setFrameInterval:",setInterval);
    RESP(displayLink,"addToRunLoop:forMode:",schedule);
    RESP(displayLink,"setPaused:",setPause);
    RESP(displayLink,"isPaused",isPaused);
    RESP(runLoopClass,"currentRunLoop",currentLoop);
    RESP(window,"makeKeyAndVisible",showWindow);
    RESP(context,"renderbufferStorage:fromDrawable:",renderStorage);
    RESP(context,"presentRenderbuffer:",presentBuffer);
    if(self==view.owner){
        if(eq(sel,"contentScaleFactor"))return (uintptr_t)getFactor;
        if(eq(sel,"setContentScaleFactor:"))return (uintptr_t)setFactor;
        if(eq(sel,"respondsToSelector:"))return (uintptr_t)viewResponds;
    }

    RESP(urlClass,"alloc",newURL);
    if(at<P>(self,0)==(P)&urlClass){
        if(eq(sel,"initFileURLWithPath:"))return (uintptr_t)urlPath;
        if(eq(sel,"release"))return (uintptr_t)releaseURL;
    }


    RESP(playerClass,"alloc",newPlayer);
    if(at<P>(self,0)==(P)&playerClass){
        if(eq(sel,"initWithContentsOfURL:error:"))return (uintptr_t)initPlayer;
        if(eq(sel,"setNumberOfLoops:"))return (uintptr_t)loops;
        if(eq(sel,"play"))return (uintptr_t)startPlayer;
        if(eq(sel,"pause")||eq(sel,"stop"))return (uintptr_t)changePlayer;
        if(eq(sel,"setVolume:"))return (uintptr_t)gainPlayer;
        if(eq(sel,"release"))return (uintptr_t)releasePlayer;
    }
    if(at<P>(self,0)==(P)&playerClass&&eq(sel,"isPlaying"))return (uintptr_t)playerPlaying;
    RESP(eventObject,"allTouches",allTouches);
    RESP(touchesObject,"countByEnumeratingWithState:objects:count:",enumerateContact);
    RESP(contact,"phase",phaseOf);
    RESP(contact,"locationInView:",pointOf);
    RESP(contact,"previousLocationInView:",pointOf);
    RESP(dataClass,"dataWithBytes:length:",copyData);
    RESP(prefs,"setObject:forKey:",writeDefault);
    RESP(prefs,"synchronize",syncDefaults);
    if(at<P>(self,0)==(P)&dataClass){
        if(eq(sel,"length"))return (uintptr_t)dataLength;
        if(eq(sel,"bytes"))return (uintptr_t)dataBytes;
    }
#undef RESP
    stop("unsupported selector",sel);
}
static int uiMain(int argc,char **argv,P principal,P de){
    if(argc!=1||!argv||principal||de||!pool.refs)stop("UIApplicationMain arguments");
    puts("UIApplicationMain principal=nil delegate=nil");
    P obj[64]={};
    for(auto &it:objects){
        if(it.id<0||it.id>=64)stop("object id");
        if(eq(it.name,"IBFirstResponder"))continue;
        obj[it.id]=instance(it.id);
        if(obj[it.id]!=(P)&app&&obj[it.id]!=(P)&window)owners[it.id]={obj[it.id],1};
    }
    auto send=(void(*)(P,const char*,P))sendMessage;
    for(auto &link:outlets){
        if(!obj[link.source]||!obj[link.dest])stop("unresolved outlet");
        send(obj[link.source],link.selector,obj[link.dest]);
    }
    if(!delegate)stop("no delegate");
    send(delegate,"applicationDidFinishLaunching:",(P)&app);
    puts("applicationDidFinishLaunching returned");loopProbe();stop("observer limit");
}
#include "streams.inc"
static uintptr_t platform(const char *symbol){
#define BIND(lib,n,v) if(eq(n,symbol))return (uintptr_t)v
    BIND("CoreFoundation","_kCFCoreFoundationVersionNumber",&cfABI);
    BIND("libobjc","_objc_readClassPair",readPair);
    BIND("libobjc","_objc_msgSend",sendMessage);
    BIND("libobjc","_objc_setProperty_nonatomic",property);
    BIND("Foundation","_OBJC_CLASS_$_NSAutoreleasePool",&poolClass);
    BIND("Foundation","_OBJC_CLASS_$_NSBundle",&bundleClass);
    BIND("CoreFoundation","_OBJC_CLASS_$_NSUserDefaults",&prefsClass);
    BIND("CoreFoundation","___CFConstantStringClassReference",&constantClass);
    BIND("UIKit","_OBJC_CLASS_$_UIApplication",&appClass);
    BIND("UIKit","_OBJC_CLASS_$_UIViewController",&controllerClass);
    BIND("CoreFoundation","_OBJC_CLASS_$_NSObject",&baseClass);
    BIND("UIKit","_UIApplicationMain",uiMain);
    BIND("Foundation","_NSSearchPathForDirectoriesInDomains",directories);
    BIND("libSystem","_chdir",changeDir);
    BIND("libSystem","_fopen",openFile);
    BIND("libSystem","_fclose",fclose);
    BIND("libSystem","_fread",readFile);
    BIND("libSystem","_fseek",fseek);
    BIND("libSystem","_ftell",ftell);
    BIND("libSystem","_atoi",atoi);
    BIND("UIKit","_OBJC_CLASS_$_UIDevice",&deviceClass);
    BIND("UIKit","_OBJC_CLASS_$_UIScreen",&screenClass);
    BIND("Foundation","_OBJC_CLASS_$_NSString",&stringClass);
    BIND("libc++","__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE6assignEPKc",setText);
    BIND("libc++","__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE6appendEPKc",appendText);
    BIND("libc++","__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE6appendEPKcm",appendBytes);
    BIND("libc++","__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE9push_backEc",pushChar);
    BIND("libc++","__ZNKSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE7compareEPKc",compareText);
    BIND("libSystem","_snprintf",appleSnprintf);
    BIND("libSystem","_strcpy",copyC);
    BIND("libSystem","_printf",applePrintf);
    BIND("libSystem","_vprintf",appleVprintf);
    BIND("Foundation","_NSLog",appleLog);
    BIND("libSystem","__DefaultRuneLocale",&ascii);
    BIND("libSystem","_strcasecmp",strcasecmp);
    BIND("libSystem","___tolower",toLower);
    BIND("libSystem","___maskrune",maskRune);
    BIND("libSystem","_atof",atof);
    BIND("UIKit","_OBJC_CLASS_$_UIView",&viewClass);
    BIND("libobjc","_objc_msgSendSuper2",superFrame);
    BIND("QuartzCore","_OBJC_CLASS_$_CAEAGLLayer",&layerClass);
    BIND("CoreFoundation","_OBJC_CLASS_$_NSDictionary",&dictClass);
    BIND("Foundation","_OBJC_CLASS_$_NSNumber",&numberClass);
    BIND("OpenGLES","_OBJC_CLASS_$_EAGLContext",&glClass);
    BIND("OpenGLES","_kEAGLColorFormatRGBA8",&rgbaValue);
    BIND("OpenGLES","_kEAGLDrawablePropertyColorFormat",&colorKey);
    BIND("OpenGLES","_kEAGLDrawablePropertyRetainedBacking",&backingKey);
    BIND("OpenGLES","_glGenBuffers",glGenBuffers);
    BIND("OpenGLES","_glBindBuffer",glBindBuffer);
    BIND("OpenGLES","_glBufferData",upload);
    BIND("OpenGLES","_glGenTextures",glGenTextures);
    BIND("OpenGLES","_glBindTexture",glBindTexture);
    BIND("OpenGLES","_glTexImage2D",texImage);
    BIND("OpenGLES","_glTexParameteri",glTexParameteri);
    BIND("OpenGLES","_glPixelStorei",glPixelStorei);
    BIND("AudioToolbox","_AudioSessionInitialize",audioSession);
    BIND("OpenAL","_alcOpenDevice",openAL);
    BIND("Foundation","_NSClassFromString",findClass);
    BIND("libobjc","_objc_sync_enter",enter);
    BIND("libobjc","_objc_sync_exit",leave);
    BIND("libSystem","_time",time);
    BIND("libSystem","_srandom",srandom);
    BIND("CoreFoundation","_OBJC_CLASS_$_NSMutableArray",&arrayClass);
    BIND("Foundation","_OBJC_CLASS_$_NSMutableString",&mutableStringClass);
    BIND("CoreFoundation","_OBJC_CLASS_$_NSLocale",&localeClass);
    BIND("CoreFoundation","_NSLocaleCountryCode",&localeKey);
    BIND("libSystem","_mach_absolute_time",absoluteTime);
    BIND("libSystem","_mach_timebase_info",timeBase);
    BIND("libc++","__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE6__initEPKcmm",initReserved);
    BIND("libc++","__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEC1ERKS5_mmRKS4_",substring);
    BIND("libc++","__ZNKSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE4findEcm",findChar);
    BIND("libc++","__ZNKSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE5rfindEcm",rfindChar);
    BIND("libc++","__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE6__initEmc",initFill);
    BIND("libc++","__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE6resizeEmc",resizeText);
    BIND("Foundation","_OBJC_CLASS_$_NSFileManager",&fileManagerClass);
    BIND("UIKit","_OBJC_CLASS_$_UIImage",&imageClass);
    BIND("CoreGraphics","_CGImageRetain",retainImage);
    BIND("CoreGraphics","_CGImageRelease",releaseImage);
    BIND("CoreGraphics","_CGImageGetWidth",imageWidth);
    BIND("CoreGraphics","_CGImageGetHeight",imageHeight);
    BIND("CoreGraphics","_CGColorSpaceCreateDeviceRGB",rgbSpace);
    BIND("CoreGraphics","_CGColorSpaceRelease",releaseSpace);
    BIND("CoreGraphics","_CGBitmapContextCreate",bitmap);
    BIND("CoreGraphics","_CGBitmapContextGetData",getData);
    BIND("CoreGraphics","_CGContextClearRect",clearBitmap);
    BIND("CoreGraphics","_CGContextTranslateCTM",translate);
    BIND("CoreGraphics","_CGContextDrawImage",drawBitmap);
    BIND("CoreGraphics","_CGContextRelease",releaseBitmap);
    BIND("OpenGLES","_glTexSubImage2D",textureUpdate);
    BIND("libSystem","_usleep",usleep);
    BIND("CoreFoundation","_CFAbsoluteTimeGetCurrent",cfNow);
    BIND("libSystem","_rand",rand);
    BIND("libSystem","_random",random);
    BIND("libSystem","_vsnprintf",formatApple);
    BIND("libSystem","_pthread_create",startThread);
    BIND("CoreFoundation","_OBJC_CLASS_$_NSRunLoop",&runLoopClass);
    BIND("CoreFoundation","_NSDefaultRunLoopMode",&defaultModeKey);
    BIND("Foundation","_NSSelectorFromString",selector);
    BIND("OpenGLES","_glAlphaFunc",glAlphaFunc);
    BIND("OpenGLES","_glBindFramebufferOES",glBindFramebufferOES);
    BIND("OpenGLES","_glBindRenderbufferOES",glBindRenderbufferOES);
    BIND("OpenGLES","_glBlendFunc",glBlendFunc);
    BIND("OpenGLES","_glCheckFramebufferStatusOES",framebuffer);
    BIND("OpenGLES","_glClear",glClear);
    BIND("OpenGLES","_glClearColor",glClearColor);
    BIND("OpenGLES","_glClearDepthf",glClearDepthf);
    BIND("OpenGLES","_glColorPointer",glColorPointer);
    BIND("OpenGLES","_glDeleteBuffers",glDeleteBuffers);
    BIND("OpenGLES","_glDeleteFramebuffersOES",glDeleteFramebuffersOES);
    BIND("OpenGLES","_glDeleteRenderbuffersOES",glDeleteRenderbuffersOES);
    BIND("OpenGLES","_glDeleteTextures",glDeleteTextures);
    BIND("OpenGLES","_glDepthFunc",glDepthFunc);
    BIND("OpenGLES","_glDepthMask",glDepthMask);
    BIND("OpenGLES","_glDisable",glDisable);
    BIND("OpenGLES","_glDiscardFramebufferEXT",glDiscardFramebufferEXT);
    BIND("OpenGLES","_glDrawElements",elements);
    BIND("OpenGLES","_glEnable",glEnable);
    BIND("OpenGLES","_glEnableClientState",glEnableClientState);
    BIND("OpenGLES","_glFramebufferRenderbufferOES",glFramebufferRenderbufferOES);
    BIND("OpenGLES","_glGenFramebuffersOES",glGenFramebuffersOES);
    BIND("OpenGLES","_glGenRenderbuffersOES",glGenRenderbuffersOES);
    BIND("OpenGLES","_glGetFloatv",glGetFloatv);
    BIND("OpenGLES","_glGetRenderbufferParameterivOES",glGetRenderbufferParameterivOES);
    BIND("OpenGLES","_glLoadIdentity",glLoadIdentity);
    BIND("OpenGLES","_glLoadMatrixf",glLoadMatrixf);
    BIND("OpenGLES","_glMatrixMode",glMatrixMode);
    BIND("OpenGLES","_glMultMatrixf",glMultMatrixf);
    BIND("OpenGLES","_glOrthof",glOrthof);
    BIND("OpenGLES","_glPopMatrix",glPopMatrix);
    BIND("OpenGLES","_glPushMatrix",glPushMatrix);
    BIND("OpenGLES","_glRenderbufferStorageOES",glRenderbufferStorageOES);
    BIND("OpenGLES","_glTexCoordPointer",glTexCoordPointer);
    BIND("OpenGLES","_glTexEnvf",glTexEnvf);
    BIND("OpenGLES","_glTranslatef",glTranslatef);
    BIND("OpenGLES","_glVertexPointer",glVertexPointer);
    BIND("OpenGLES","_glViewport",glViewport);
    BIND("libc++","___cxa_guard_acquire",onceAcquire);
    BIND("libc++","___cxa_guard_release",onceRelease);
    BIND("libc++","___cxa_guard_abort",onceAbort);
    BIND("CoreFoundation","_OBJC_CLASS_$_NSURL",&urlClass);
    BIND("OpenAL","_alcCreateContext",alcCreateContext);
    BIND("OpenAL","_alcMakeContextCurrent",setAudioContext);
    BIND("OpenAL","_alcDestroyContext",alcDestroyContext);
    BIND("OpenAL","_alcCloseDevice",alcCloseDevice);
    BIND("OpenAL","_alcGetProcAddress",procAL);
    BIND("OpenAL","_alDeleteBuffers",alDeleteBuffers);
    BIND("OpenAL","_alDeleteSources",alDeleteSources);
    BIND("OpenAL","_alGenBuffers",alGenBuffers);
    BIND("OpenAL","_alGenSources",alGenSources);
    BIND("OpenAL","_alGetError",alGetError);
    BIND("OpenAL","_alGetSourcei",alGetSourcei);
    BIND("OpenAL","_alSourcef",alSourcef);
    BIND("OpenAL","_alSourcei",alSourcei);
    BIND("OpenAL","_alSourcePause",alSourcePause);
    BIND("OpenAL","_alSourcePlay",alSourcePlay);
    BIND("OpenAL","_alSourceStop",alSourceStop);
    BIND("AudioToolbox","_ExtAudioFileOpenURL",openAudio);
    BIND("AudioToolbox","_ExtAudioFileGetProperty",getAudioInfo);
    BIND("AudioToolbox","_ExtAudioFileSetProperty",setAudioInfo);
    BIND("AudioToolbox","_ExtAudioFileRead",readAudio);
    BIND("AudioToolbox","_ExtAudioFileDispose",disposeAudio);
    BIND("libSystem","_tan",static_cast<double(*)(double)>(tan));
    BIND("libSystem","_asin",static_cast<double(*)(double)>(asin));
    BIND("libSystem","_atan",static_cast<double(*)(double)>(atan));
    BIND("libSystem","_atan2f",static_cast<float(*)(float,float)>(atan2f));
    BIND("libSystem","_pow",static_cast<double(*)(double,double)>(pow));
    BIND("libSystem","_frexp",static_cast<double(*)(double,int*)>(frexp));
    BIND("libSystem","_ldexp",static_cast<double(*)(double,int)>(ldexp));
    BIND("libSystem","___sincos_stret",sincosWide);
    BIND("libSystem","_puts",puts);
    BIND("libSystem","_strchr",static_cast<const char*(*)(const char*,int)>(strchr));
    BIND("libSystem","_cos",static_cast<double(*)(double)>(cos));
    BIND("libSystem","_memset_pattern16",pattern16);
    BIND("AVFoundation","_OBJC_CLASS_$_AVAudioPlayer",&playerClass);

    BIND("CoreFoundation","_OBJC_CLASS_$_NSData",&dataClass);
#undef BIND
    for(auto &row:streams)if(eq(row.name,symbol))return row.p;
    stop("unbound adapter",symbol);
}
int main(int argc,char **argv){
    setvbuf(stdout,nullptr,_IONBF,0);
    if(argc<10)stop("expected bundle documents language width height CF_ABI idiom scale country");
    if(!realpath(argv[1],root)||!realpath(argv[2],docs)||!strcmp(root,docs))stop("directories");
    region=argv[9];if(strlen(region)!=2)stop("region");
    cfABI=atof(argv[6]);idiom=atoi(argv[7]);density=atof(argv[8]);
    printf("idiom=%ld scale=%g\n",idiom,density);
    if((idiom!=0&&idiom!=1)||density<=0)stop("display parameters");
    screen={0,0,atof(argv[4]),atof(argv[5])};
    printf("diagnostic CF_ABI=%g language=%s bounds=%gx%g page=%d\n",cfABI,argv[3],screen.w,screen.h,getpagesize());
    if(!(screen.w>0&&screen.h>0))stop("window dimensions");
    if(const char *limit=getenv("OBSERVE_FRAMES")){
        observationFrames=atoi(limit);
        if(observationFrames<1||observationFrames>3000)stop("observer budget");
    }
    printf("observation limit=%d\n",observationFrames);
    parseInput(argc-10,argv+10);
    app.isa=(P)&appClass;window.isa=(P)&windowClass;window.refs=1;
    bundle.isa=(P)&bundleClass;prefs.isa=(P)&prefsClass;
    lang={(P)&constantClass,1,argv[3],nullptr};langs.first=(P)&lang;
    bundlePath={(P)&constantClass,1,root,nullptr};
    documentPath={(P)&constantClass,1,docs,nullptr};paths.first=(P)&documentPath;
    initLocale();prepare();
    for(auto &c:classes)readPair(guest+c.slot,guest,nullptr);
    for(auto &c:classes)if(c.early)((void(*)(P,const char*))sendMessage)(guest+c.slot,"load");
    initialize();
    printf("LC_MAIN +%x\n",entry);
    char name[]="wog";char *args[]={name,nullptr};
    return run<int>(entry,1,args);
}
