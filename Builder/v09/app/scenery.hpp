#pragma once
// Optional extension at constant projection density. Never expose gameplay geometry.
static int wing08;
static int backing08(int w){return w+wing08*2;}
namespace scenery08 {
struct Tag {GLuint id;int w,h,kind;};
static Tag tags[512];
struct Fingerprint {unsigned long long hash;int w,h,kind;};
static Fingerprint known[48];
static unsigned cursor;
static int aperture;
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
static void decoded(const char*path,const void*ptr,int w,int h){
    if(!wing08||!ptr||w>4096||h>4096)return;
    // Only opaque sky families with checked side layers. Keep complex horizons bounded.
    bool sky=!strcmp(path,"res/images/levelimages/sky_blue2a.png")||
             !strcmp(path,"res/images/levelimages/sky_pissyellowstripes.png");
    if(!sky&&strcmp(path,"res/levels/EconomicDivide/cliff_left.png")&&
        strcmp(path,"res/levels/EconomicDivide/cliff_right.png")&&
        strcmp(path,"res/images/levelimages/bush_fg1a.png")&&
        strcmp(path,"res/images/levelimages/bush_leafy_1.png")&&
        strcmp(path,"res/images/levelimages/bush_leafy_1b.png")&&
        strcmp(path,"res/images/levelimages/tree_sil_1.png")&&
        strcmp(path,"res/images/levelimages/tree_stripe1.png")&&
        strcmp(path,"res/images/levelimages/hill_fg1a.png"))return;
    if(sky){
        auto b=static_cast<const unsigned char*>(ptr);
        for(int i=0;i<w*h;i++)if(b[4*i+3]!=255)return;
    }
    known[cursor++%48]={fingerprint(ptr,w,h),w,h,sky?1:2};
}
static void store(GLuint id,int w,int h){
    if(wing08&&id)tags[id%512]={id,w,h,0};
}
static void upload(GLuint id,int level,int x,int y,int w,int h,const void* ptr){
    if(!wing08)return;
    auto&t=tags[id%512];t.kind=0;
    if(!ptr||!id||level||x||y||t.id!=id||w!=t.w||h!=t.h||w<1||h<1)return;
    for(auto& f:known)if(f.w==w&&f.h==h&&f.hash==fingerprint(ptr,w,h)){
        t.kind=f.kind;return;
    }
}
template<class V> static bool allow(GLuint id,const V*v,int n,int order){
    auto&t=tags[id%512];
    if(t.id!=id||!id||!t.kind)return false;
    if(t.kind==1&&order==1&&n==1){
        // Insist on a nonrotated, opaque canvas covering the original view.
        for(int j=0;j<4;j++)if(v[j].color[3]!=255)return false;
        if(v[0].x!=v[1].x||v[2].x!=v[3].x||v[0].y!=v[2].y||v[1].y!=v[3].y||
          v[0].y<768||v[1].y>0||v[0].x>0||v[2].x<1024)return false;
        int l=int(-v[0].x),r=int(v[2].x-1024);
        aperture=l<r?l:r;
        if(aperture>wing08)aperture=wing08;
    }
    return aperture>0;
}
}
