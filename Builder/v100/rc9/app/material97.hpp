#pragma once
// Only describes pixels already selected and decoded by the program.
// Fingerprints live across GL context changes, bindings do not.
namespace material97 {
struct Edge {
    int span;
    float contour[13],slope;
};
struct Graphic { unsigned long long name;int w,h;float aspect;Edge edge[2]; };
static constexpr Graphic graphics[]={
#include "edges97.inc"
};
enum { Font=-2,Effect=-1,Goo=-3,Movie=-4,Black=-5,Unknown=0 };
struct Identity {unsigned long long hash;int w,h,role;};
static Identity known[512];
static unsigned cursor;
static pthread_mutex_t gate=PTHREAD_MUTEX_INITIALIZER;
static int role(const char *p,int w,int h){
    if(!strncmp(p,"res/fonts/",10))return Font;
    if(!strncmp(p,"res/images/fx/",14))return Effect;
    if(!strncmp(p,"res/balls/",10))return Goo;
    if(!strncmp(p,"res/movie/",10))return Movie;
    if(!wing08||w<96)return Unknown;
    unsigned long long key=14695981039346656037ull;
    for(auto s=(const unsigned char*)p;*s;++s)key=(key^*s)*1099511628211ull;
    for(unsigned i=0;i<sizeof(graphics)/sizeof(*graphics);++i){
        auto& m=graphics[i];if(m.name==key&&m.w==w&&m.h==h)return i+1;
    }
    return Unknown;
}
static void decode(const char *path,const void* pixels,int w,int h){
    int r=role(path,w,h);if(!pixels)return;
    if(w>0&&h>0&&w<=4096&&h<=4096){
        const auto*b=static_cast<const unsigned char*>(pixels);bool black=true;
        for(int i=0;i<w*h;i++)if(b[4*i]||b[4*i+1]||b[4*i+2]||b[4*i+3]!=255){black=false;break;}
        if(black)r=Black;
    }
    if(!r)return;
    auto hash=scenery08::fingerprint(pixels,w,h);
    pthread_mutex_lock(&gate);
    for(auto &e:known)if(e.hash==hash&&e.w==w&&e.h==h){
        if(e.role!=r)e.role=Unknown;
        pthread_mutex_unlock(&gate);return;
    }
    known[cursor++%512]={hash,w,h,r};
    pthread_mutex_unlock(&gate);
}
struct Surface {GLuint id;int w,h,role;};
struct Region {GLuint id;int x,y,w,h,role;};
static Surface surfaces[512];
static Region fx[512];
static unsigned fxHigh;
static void storage(GLuint id,int w,int h){
    if(!id)return;
    for(auto&r:fx)if(r.id==id)r={};
    surfaces[id%512]={id,w,h,0};
}
static void upload(GLuint id,int level,int x,int y,int w,int h,const void* pixels){
    auto&p=surfaces[id%512];if(!id||p.id!=id)return;
    p.role=Unknown;
    bool valid=!level&&pixels&&x>=0&&y>=0&&w>0&&h>0&&w<=p.w-x&&h<=p.h-y;
    for(auto&r:fx)if(r.id==id&&(!valid||(x<r.x+r.w&&x+w>r.x&&y<r.y+r.h&&y+h>r.y)))r={};
    if(!valid)return;
    int kind=Unknown;bool scanned=false;unsigned long long hash=0;
    pthread_mutex_lock(&gate);
    for(auto&e:known)if(e.w==w&&e.h==h){
        if(!scanned){hash=scenery08::fingerprint(pixels,w,h);scanned=true;}
        if(hash==e.hash){kind=e.role;break;}
    }
    pthread_mutex_unlock(&gate);
    if(w==p.w&&h==p.h)p.role=kind;
    else if(kind==Effect||kind==Goo||kind==Movie||kind==Black)for(unsigned i=0;i<512;i++)if(!fx[i].id){
        fx[i]={id,x,y,w,h,kind};if(i>=fxHigh)fxHigh=i+1;break;
    }
}
static int page(GLuint id){
    auto&p=surfaces[id%512];return id&&p.id==id?p.role:Unknown;
}
template<class V>static bool category(GLuint id,const V* v,int category){
    auto&p=surfaces[id%512];if(!id||p.id!=id)return false;
    if(p.role==category)return true;
    if(p.role||p.w!=1024||p.h!=1024)return false;
    float l=v[0].u*1024,t=v[1].v*1024,r=v[2].u*1024,b=v[0].v*1024;
    for(unsigned i=0;i<fxHigh;i++){
        auto&a=fx[i];
        if(!a.id)continue;
        if(id==a.id&&l==a.x&&r==a.x+a.w&&t==a.y&&b==a.y+a.h&&a.role==category)return true;
    }
    return false;
}
template<class V>static bool effect(GLuint id,const V*v){return category(id,v,Effect);}
template<class V>static bool black(GLuint id,const V*v){return category(id,v,Black);}
template<class V>static bool movie(GLuint id,const V*v){return category(id,v,Movie);}
template<class V>static bool goo(GLuint id,const V*v){return category(id,v,Goo);}
}
