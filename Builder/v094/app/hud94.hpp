#pragma once
// An in-flight pointer keeps its transform until up/cancel. No game coordinate
// or action is selected by this adapter. Rectangles come from submitted quads.
namespace hud94 {
struct Box {
    int l,t,r,b,dx,dy;
    bool contains(double x,double y)const{
        // Presentation support in the original raster, including the transparent
        // inset accepted by the guest outside the submitted UI quads. This
        // only chooses the inverse transform, never a button or an action.
        constexpr int margin=20;
        return r>l&&b>t&&l+dx-margin<=x&&x<=r+dx+margin&&t+dy-margin<=y&&y<=b+dy+margin;
    }
};
struct State { Box side[2]; } draft,present;
static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
static Box gesture[32];

static bool following;
static void publish(){
    pthread_mutex_lock(&lock);
    present=draft;
    display92::publish();
    pthread_mutex_unlock(&lock);
}
static bool inverse(int id,int phase,double& x,double& y,int width,display92::Fit& fit){
    pthread_mutex_lock(&lock);
    fit=display92::shown();
    if(id<0||id>=32){pthread_mutex_unlock(&lock);return false;}
    auto &held=gesture[id];
    if(phase==0){
        held={};
        if(fit.width){
            double wx=x,wy=y;fit.inverse(wx,wy,width);
            if(wx>=0&&wx<width&&wy>=0&&wy<768)
                for(auto box:present.side)if(box.contains(x,y)){held=box;break;}
        }
    }
    bool hit=held.r>held.l;
    if(hit){x-=held.dx;y-=held.dy;}
    if(phase==3||phase==4)held={};
    pthread_mutex_unlock(&lock);
    return hit;
}
template<class V,class F> static Box observe(int kind,const V* v,int count,int w,int h,F fit){
    int l=w,t=h,r=0,b=0,alpha=0;
    if(!fit.width||(!following&&kind!=4&&kind!=5)||!v||!count){following=false;return {};}
    for(int j=0;j<4*count;j++){
        float x=v[j].x,y=v[j].y;
        if(!(x>=0&&x<=w&&y>=0&&y<=h)){following=false;return {};}
        if(x<l)l=int(x);
        if(x>r)r=int(x+.5f);
        if(y<t)t=int(y);
        if(y>b)b=int(y+.5f);
        if(v[j].color[3]>alpha)alpha=v[j].color[3];
    }
    bool button=kind==4||kind==5;
    if(button&&alpha&&t>h*.7f&&r>l&&b>t&&((kind==4&&l>w*.8f)||(kind==5&&r<w*.2f))){
        int ix=kind==4;
        int x=ix?r:l;
        int dx=fit.width?fit.left(w)+int(x*fit.scale(w)+.5)-x:0;
        int dy=fit.width?fit.top+int(b*fit.scale(w)+.5)-b:0;
        Box box{l,t,r,b,dx,dy};
        draft.side[ix]=box;
        following=ix;
        return box;
    }
    // The text is the contiguous bottom-aligned sequence between the tagged
    // assets. Leave the first nonconforming batch and everything after it alone.
    Box a=draft.side[1];
    if(following&&alpha&&r<=a.l&&l>w/2&&t>=a.t-4&&b<=h&&r>l)return a;
    following=false;
    return {};
}

struct Mapped {double u,v;int phase;bool extension;};
static Mapped unproject(int id,int phase,double u,double v,int w,int wing){
    display92::Fit fit;
    double sy=v;
    bool hud=inverse(id,phase,u,v,w,fit);
    if(!hud)fit.inverse(u,v,w);
    bool extra=!hud&&fit.width&&sy>=0&&sy<768&&u>=0&&u<w&&v<0;
    if(phase&&((wing&&(u<0||u>=w))||(fit.width&&(u<0||u>=w||(v<0&&!extra)||v>=768))))phase=4;
    return {u,v,phase,extra};
}
}
