#include <stdio.h>
#include <unistd.h>
#include <android/log.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "fix.inc"
using byte=unsigned char;
using P=byte*;
extern "C" byte guest[],globals[];
#define LOG(...) __android_log_print(ANDROID_LOG_INFO,"GooNative",__VA_ARGS__)

template<typename T> static T& at(P p,int off){return *reinterpret_cast<T*>(p+off);}
template<class R=void,class... Args> static R run(unsigned offset, Args... args){
    return reinterpret_cast<R(*)(Args...)>(guest+offset)(args...);
}
#include <pthread.h>
static pthread_mutex_t heapLock=PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP;
struct HeapGuard {
    HeapGuard(){if(pthread_mutex_lock(&heapLock))abort();}
    ~HeapGuard(){if(pthread_mutex_unlock(&heapLock))abort();}
};
struct alignas(16) Chunk {Chunk *prev,*next; size_t bytes; uintptr_t check; unsigned site;};
static Chunk *head;
static size_t liveBytes,peakBytes,liveChunks;
static uintptr_t guard;
static_assert(sizeof(void*)==8 && sizeof(Chunk)%16==0);
__attribute__((noinline)) static P obtain(size_t n){
    HeapGuard lock;
    if(n>32*1024*1024 || liveBytes+n>128*1024*1024)abort();
    Chunk *c=(Chunk*)calloc(1,sizeof(Chunk)+n+1) /* explicit trailing NUL reserve */;
    if(!c)abort();
    uintptr_t call=(uintptr_t)__builtin_return_address(0)-(uintptr_t)guest;
    c->site=(call>=4&&call<0xea500)?unsigned(call-4):0;
    if(head)head->prev=c;
    c->next=head; head=c; c->bytes=n; c->check=guard^(uintptr_t)c;
    ++liveChunks; liveBytes+=n;
    if(liveBytes>peakBytes)peakBytes=liveBytes;
    return (P)(c+1);
}
static void allocationSites(){
    HeapGuard lock;
    struct Total {unsigned site,blocks;size_t bytes;};
    Total totals[1024]={};
    for(Chunk *c=head;c;c=c->next){
        for(auto &t:totals)if(!t.blocks||t.site==c->site){
            t.site=c->site;t.blocks++;t.bytes+=c->bytes;break;
        }
    }
    for(auto &t:totals)if(t.blocks>=200||t.bytes>=1024*1024)
        printf("heap caller=+%x blocks=%u bytes=%zu\n",t.site,t.blocks,t.bytes);
}
static Chunk *checked(P p){
    HeapGuard lock;
    Chunk *c=(Chunk*)p-1;
    if(c->check!=(guard^(uintptr_t)c)||c->bytes>liveBytes||!liveChunks)abort();
    return c;
}
static void discard(P p){
    HeapGuard lock;
    if(!p)return;
    Chunk *c=checked(p);
    if(c->prev)c->prev->next=c->next;else head=c->next;
    if(c->next)c->next->prev=c->prev;
    --liveChunks; liveBytes-=c->bytes; c->check=0;
    free(c);
}
static P resizeGuest(P p,size_t n){
    P v=obtain(n);
    if(p){
        size_t bytes=checked(p)->bytes;
        memcpy(v,p,n<bytes?n:bytes);
        discard(p);
    }
    return v;
}
static P obtainArray(size_t count,size_t size){
    if(size && count>SIZE_MAX/size)abort();
    return obtain(count*size);
}
static void zero(P p,size_t n){memset(p,0,n);}
static uintptr_t platform(const char*);
extern "C" byte traps[];
extern "C" [[noreturn]] void missing(unsigned n,uintptr_t lr){
    const auto &i=imports[n];
    printf("STOP symbol=%s slot=+%x caller=+%lx\n",i.name,i.slot,lr-(uintptr_t)guest-4);
    _Exit(78);
}
#include "starts.inc"
static bool functionStart(uintptr_t address){
    uintptr_t d=address-(uintptr_t)guest;
    for(unsigned offset:starts)if(d==offset)return true;
    return false;
}
struct Registration {P fn,object;};
static Registration registrations[256];
static void destroyString(P);
static int registered,strings;
static bool constructing;
static int registerExit(P fn,P obj,P dso){
    HeapGuard lock;
    if(registered>=256||dso!=guest)abort();
    if(!constructing){
        auto off=(uintptr_t)obj-(uintptr_t)guest;
        bool string=fn==(P)destroyString;
        if((string&&(off<0x11c000||off>0x15c000-24))||
           (!string&&(!functionStart((uintptr_t)fn)||(obj&&(off<0x11c000||off>=0x15c000))))){
            printf("STOP unqualified late destructor fn=%lx obj=%lx\n",(uintptr_t)fn-(uintptr_t)guest,off);_Exit(78);
        }
        if(string)printf("late string registration +%lx\n",off);
        else printf("late registration fn=+%lx object=+%lx\n",(uintptr_t)fn-(uintptr_t)guest,off);
    }
    registrations[registered++]={fn,obj};return 0;
}
// Apple's alternate libc++ string layout. Never pass a guest string to Bionic libc++.
static void destroyString(P p){
    if(p[23]&0x80)discard(at<P>(p,0));
    memset(p,0,24);
}
static void initString(P dest,const byte *src,size_t n){
    if(n>=32*1024*1024)abort();
    memset(dest,0,24);
    if(n<23){
        if(n)memcpy(dest,src,n);
        dest[23]=(byte)n;
    }else{
        size_t cap=(n+16)&~size_t(15);
        P buf=obtain(cap);
        memcpy(buf,src,n);
        at<P>(dest,0)=buf;
        at<size_t>(dest,8)=n;
        at<size_t>(dest,16)=cap|(1ULL<<63);
    }
    if(constructing)++strings;
}
static P copyString(P dest,P src){
    bool large=src[23]&0x80;
    if(!large && src[23]>22)abort();
    initString(dest,large?at<P>(src,0):src,large?at<size_t>(src,8):src[23]);
    return dest;
}
static P assignString(P dest,P src){
    if(dest!=src){
        alignas(8) byte tmp[24];
        copyString(tmp,src);
        destroyString(dest);
        memcpy(dest,tmp,24);
    }
    return dest;
}
// Real Itanium vtable address points from the NDK static ABI library.
// Only graph-closed descriptors of this image may participate in a cast.
extern "C" const uintptr_t classTable[] asm("_ZTVN10__cxxabiv117__class_type_infoE");
extern "C" const uintptr_t singleTable[] asm("_ZTVN10__cxxabiv120__si_class_type_infoE");
extern "C" const uintptr_t multipleTable[] asm("_ZTVN10__cxxabiv121__vmi_class_type_infoE");
extern "C" void *ndkCast(const void*,const void*,const void*,ptrdiff_t) asm("__dynamic_cast");
static bool validType(P p){
    uintptr_t key=(uintptr_t)p-(uintptr_t)guest;
    size_t lo=0,hi=sizeof closedTypes/sizeof *closedTypes;
    while(lo<hi){
        size_t mid=(lo+hi)/2;
        if(closedTypes[mid]==key)return true;
        if(closedTypes[mid]<key)lo=mid+1;else hi=mid;
    }
    return false;
}
static P castGuest(P obj,P source,P target,ptrdiff_t hint){
    if(!obj)return nullptr;
    P vptr=at<P>(obj,0);
    uintptr_t offset=(uintptr_t)vptr-(uintptr_t)guest;
    if(offset<0x11c010||offset>=0x12c000||offset%8||
       !validType(at<P>(vptr,-8))||!validType(source)||!validType(target))abort();
    return (P)ndkCast(obj,source,target,hint);
}
static double power10(double n){return pow(10.,n);}
struct TrigPair {float s,c;};
static TrigPair sincosPair(float a){return {sinf(a),cosf(a)};}
static uintptr_t resolve(const char *n){
#define MAP(k,v) if(strcmp(n,k)==0)return (uintptr_t)v
    MAP("_malloc",obtain);MAP("__Znwm",obtain);MAP("__Znam",obtain);
    MAP("_calloc",obtainArray);MAP("_realloc",resizeGuest);
    MAP("_free",discard);MAP("__ZdlPv",discard);MAP("__ZdaPv",discard);
    MAP("_memcpy",memcpy);MAP("_memset",memset);MAP("_memmove",memmove);MAP("_bzero",zero);
    MAP("_memcmp",memcmp);MAP("_strlen",strlen);MAP("_strcmp",strcmp);MAP("_strncmp",strncmp);
    MAP("_acos",static_cast<double(*)(double)>(acos));MAP("_sin",static_cast<double(*)(double)>(sin));
    MAP("_sinf",sinf);MAP("_cosf",cosf);MAP("___sincosf_stret",sincosPair);
    MAP("___stack_chk_guard",&guard);
    MAP("___cxa_atexit",registerExit);MAP("___exp10",power10);
    MAP("___dynamic_cast",castGuest);
    MAP("__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE6__initEPKcm",initString);
    MAP("__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEaSERKS5_",assignString);
    MAP("__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEC1ERKS5_",copyString);
    MAP("__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEED1Ev",destroyString);
#undef MAP
    abort();
}
// The loader makes exactly one validated copy. No guest code runs against partial fixups.
alignas(16) static byte initializedData[0x10000];

static void prepare(){
    if((uintptr_t)globals-(uintptr_t)guest!=0x11c000)abort();
    arc4random_buf(&guard,sizeof guard);
    guard&=~uintptr_t(255);
    memcpy(initializedData,globals,sizeof initializedData);
    byte used[0x10000/8]={};
    auto put=[&](unsigned slot,uintptr_t p){
        unsigned d=slot-0x11c000;
        if((d&7)||d>0xfff8||used[d/8]++)abort();
        at<uintptr_t>(initializedData,d)=p;
    };
    for(const auto &r:rebases){
        if(r.target>=0x15c000)abort();
        put(r.slot,(uintptr_t)guest+r.target);
    }
    int rtti=0;
    for(const auto &i:imports){
        const uintptr_t *vt=nullptr;
        uintptr_t p=0;
        switch(i.kind){
            case Binding::Class: vt=classTable;break;
            case Binding::Single: vt=singleTable;break;
            case Binding::Multiple: vt=multipleTable;break;
            case Binding::Adapter: p=resolve(i.name);break;
            case Binding::Platform: p=platform(i.name);break;
            case Binding::Stop:
                p=(uintptr_t)traps+12*(&i-imports);
                break;
            case Binding::Absent: break;
            default: abort();
        }
        if(vt){
            if(i.add!=16 || vt[0]!=0 || !vt[1] || !vt[2])abort();
            p=(uintptr_t)(vt+2);++rtti;
        }else if(i.add || (!p&&i.kind!=Binding::Absent))abort();
        put(i.slot,p);
    }
    if(rtti!=231)abort();
    memcpy(globals,initializedData,sizeof initializedData);
}
static void initialize(){
    registered=strings=0;constructing=true;
    for(int i=0;i<13;i++)at<void(*)()>(globals,0x948+8*i)();
    constructing=false;
    // Whitelist the 17 unique registration pairs and the 50 string globals
    // observed in the independent constructor trace, including one null object.
    static const unsigned exits[][2]={
        {0xaa78,0x1289a8},{0x5e09c,0x128a18},{0x75700,0x129530},
        {0xb1d40,0x128ad8},{0xb6da4,0x128b48},{0xaae74,0x128ba0},
        {0xb1dd8,0x128ce8},{0xb9574,0x128d90},{0xaaddc,0x128ec8},
        {0x948d8,0x128f30},{0x948d8,0x128f68},{0x948d8,0x128fc8},
        {0x948dc,0x129008},{0xaae2c,0},{0xd7de8,0x12f3d0},
        {0xd9620,0x12f850},{0xdb72c,0x1588e8}
    };
    int d=0,s=0;
    for(int i=0;i<registered;++i){
        auto &r=registrations[i];
        if(r.fn==(P)destroyString){
            if(s>=50||r.object!=guest+0x129078+24*s++)abort();
        }else{
            if(d>=17||r.fn!=guest+exits[d][0]||
               r.object!=(exits[d][1]?guest+exits[d][1]:nullptr))abort();
            ++d;
        }
    }
    if(registered!=67||strings!=50)abort();
    printf("initializers=13 registrations=%d strings=%d\n",registered,strings);
}
