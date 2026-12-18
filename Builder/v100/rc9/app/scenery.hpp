#pragma once
#include "display92.hpp"
// Optional extension at constant projection density. Never expose gameplay geometry.

static int wing08;
static int backing08(int w){return w+wing08*2;}
namespace scenery08 {
struct Tag {GLuint id;int w,h,kind;};
static Tag tags[512];
struct Fingerprint {unsigned long long hash;int w,h,kind;};
static Fingerprint known[48];
static unsigned cursor;
static int aperture,extraLeft,extraRight;
static unsigned long long fingerprint(const void* ptr,int w,int h){
    auto b=static_cast<const unsigned char*>(ptr);
    unsigned long long v=14695981039346656037ull;
    for(int i=0;i<w*h;i++){
        unsigned int t;
        memcpy(&t,b+4*i,4);
        v=(v^t)*1099511628211ull;
    }
    return v;
}
}
#include "material97.hpp"
namespace scenery08 {
// Decoding may run on a loader. Publish immutable signatures only.
enum { TankBack=7,TankFront,Burst,CurvedBars,OpaqueBackdrop };
static Fingerprint opaque95[128];
static unsigned opaqueCursor95;
static pthread_mutex_t opaqueLock95=PTHREAD_MUTEX_INITIALIZER;
static constexpr const char* layers[]={
    "res/images/Tank_bg.png","res/images/Tank_fg.png",
    "res/levels/MapWorldView/bgburst.png","res/levels/MapWorldView/letterbox_top.png",
    "res/images/Tank_goo.png","res/images/Tank_goo_top.png"
};
static constexpr int layerCount=sizeof(layers)/sizeof(*layers);
static unsigned long long keyRight[layerCount];
static unsigned sizeRight[layerCount];
static unsigned long long keyHUD[2];
static unsigned sizeHUD[2];
static void identifyHUD(const char*path,const void*p,int w,int h){
    material97::decode(path,p,w,h);
    // Category of an uploaded image, never a resource selection. Only a fully
    // opaque, canvas-covering draw can use backdrop coverage at submission.
    if(p&&wing08&&w>0&&h>0&&w<=4096&&h<=4096){
        auto b=static_cast<const unsigned char*>(p);bool opaque=true;
        for(int i=0;i<w*h;i++)if(b[4*i+3]!=255){opaque=false;break;}
        if(opaque){
            auto hash=fingerprint(p,w,h);
            pthread_mutex_lock(&opaqueLock95);
            auto &slot=opaque95[opaqueCursor95++%128];
            slot={hash,w,h,OpaqueBackdrop};
            pthread_mutex_unlock(&opaqueLock95);
        }
    }
    if(p&&wing08)for(int j=0;j<layerCount;j++)if(!strcmp(path,layers[j])){
        __atomic_store_n(keyRight+j,fingerprint(p,w,h),__ATOMIC_RELEASE);
        __atomic_store_n(sizeRight+j,unsigned(w*65536+h),__ATOMIC_RELEASE);
    }
    int i=!strcmp(path,"res/images/uiMenu.png")?0:!strcmp(path,"res/images/uiRetry.png")?1:-1;
    if(i<0||!p)return;
    __atomic_store_n(keyHUD+i,fingerprint(p,w,h),__ATOMIC_RELEASE);
    __atomic_store_n(sizeHUD+i,unsigned(w*65536+h),__ATOMIC_RELEASE);
}
static void decoded(const char*path,const void*ptr,int w,int h){
    if(!ptr||w>4096||h>4096)return;
    // Only opaque sky families with checked side layers. Keep complex horizons bounded.
    bool sky=!strcmp(path,"res/images/levelimages/sky_blue2a.png")||
             !strcmp(path,"res/images/levelimages/sky_pissyellowstripes.png");
    bool right=!strncmp(path,"res/images/Tank_",16)||strstr(path,"/collectionTankHandle")!=nullptr;
    bool tall=!strcmp(path,"res/levels/GrapeVineVirus/bg.png");
    if(!sky&&!tall&&!right&&(!wing08||(strcmp(path,"res/levels/EconomicDivide/cliff_left.png")&&
        strcmp(path,"res/levels/EconomicDivide/cliff_right.png")&&
        strcmp(path,"res/images/levelimages/bush_fg1a.png")&&
        strcmp(path,"res/images/levelimages/bush_leafy_1.png")&&
        strcmp(path,"res/images/levelimages/bush_leafy_1b.png")&&
        strcmp(path,"res/images/levelimages/tree_sil_1.png")&&
        strcmp(path,"res/images/levelimages/tree_stripe1.png")&&
        strcmp(path,"res/images/levelimages/hill_fg1a.png"))))return;
    if(sky){
        auto b=static_cast<const unsigned char*>(ptr);
        for(int i=0;i<w*h;i++)if(b[4*i+3]!=255)return;
    }
    known[cursor++%48]={fingerprint(ptr,w,h),w,h,right?6:sky?1:tall?3:2};
}
static void store(GLuint id,int w,int h){
    material97::storage(id,w,h);
    if(id)tags[id%512]={id,w,h,0};
}
static void upload(GLuint id,int level,int x,int y,int w,int h,const void* ptr){
    material97::upload(id,level,x,y,w,h,ptr);
    auto&t=tags[id%512];t.kind=0;
    if(ptr&&id&&!level&&!x&&!y&&t.id==id&&w>0&&h>0&&t.w>=w&&t.w<2*w&&t.h>=h&&t.h<2*h){
        for(int j=0;j<layerCount;j++)if(__atomic_load_n(sizeRight+j,__ATOMIC_ACQUIRE)==unsigned(w*65536+h)&&
            __atomic_load_n(keyRight+j,__ATOMIC_ACQUIRE)==fingerprint(ptr,w,h)){t.kind=j<4?TankBack+j:6;return;}
        for(auto& f:known)if(f.kind==6&&f.w==w&&f.h==h&&f.hash==fingerprint(ptr,w,h)){t.kind=6;return;}
    }
    if(!ptr||!id||level||x||y||t.id!=id||w!=t.w||h!=t.h||w<1||h<1)return;
    for(int i=0;i<2;i++){
        if(__atomic_load_n(sizeHUD+i,__ATOMIC_ACQUIRE)==unsigned(w*65536+h)&&
           __atomic_load_n(keyHUD+i,__ATOMIC_ACQUIRE)==fingerprint(ptr,w,h)){
            t.kind=i+4;return;
        }
    }
    for(auto& f:known)if(f.w==w&&f.h==h&&f.hash==fingerprint(ptr,w,h)){
        t.kind=f.kind;return;
    }
    pthread_mutex_lock(&opaqueLock95);
    for(auto& f:opaque95)if(f.kind&&f.w==w&&f.h==h&&f.hash==fingerprint(ptr,w,h)){t.kind=OpaqueBackdrop;break;}
    pthread_mutex_unlock(&opaqueLock95);
}
template<class V> static bool allow(GLuint id,const V*v,int n,int order,int width,int height){
    auto&t=tags[id%512];
    if(t.id!=id||!id||!t.kind||t.kind>=3)return false;
    if(t.kind==1&&order==1&&n==1){
        // Insist on a nonrotated, opaque canvas covering the original view.
        for(int j=0;j<4;j++)if(v[j].color[3]!=255)return false;
        if(v[0].x!=v[1].x||v[2].x!=v[3].x||v[0].y!=v[2].y||v[1].y!=v[3].y||
          !(v[0].y>=height&&v[1].y<=0&&v[0].x<=0&&v[2].x>=width))return false;
        // Do not throw away the opposite edge when the original sky pans.
        extraLeft=-v[0].x>=wing08?wing08:int(-v[0].x);
        extraRight=v[2].x-width>=wing08?wing08:int(v[2].x-width);
        aperture=extraLeft+extraRight;
    }
    return aperture>0;
}
}
