#pragma once
// An in-flight pointer keeps its transform until up/cancel. No game coordinate
// or action is selected by this adapter. Rectangles come from submitted quads.
namespace hud94 {
struct Box {
    int l,t,r,b,dx,dy;int margin=20;
    bool contains(double x,double y)const{
        // Presentation support in the original raster, including the transparent
        // inset accepted by the guest outside the submitted UI quads. This
        // only chooses the inverse transform, never a button or an action.

        return r>l&&b>t&&l+dx-margin<=x&&x<=r+dx+margin&&t+dy-margin<=y&&y<=b+dy+margin;
    }
};
struct State { Box side[3]; int menuDx,inputDx; } draft,present;
static int menuGesture[32];
static Box vessel;
static int parkedInset;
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
        menuGesture[id]=present.inputDx;
        if(wing08){
            double wx=x,wy=y;fit.inverse(wx,wy,width);
            if(wx>=-wing08&&wx<width+wing08&&wy>=0&&wy<768)
                for(auto box:present.side)if(box.contains(x,y)){held=box;break;}
        }
    }
    bool hit=held.r>held.l;
    if(hit){x-=held.dx;y-=held.dy;}
    else x-=menuGesture[id];
    if(phase==3||phase==4){held={};menuGesture[id]=0;}
    pthread_mutex_unlock(&lock);
    return hit;
}
template<class V,class F> static Box observe(int kind,const V* v,int count,int w,int h,F fit){
    int l=3*w,t=3*h,r=-2*w,b=-2*h,alpha=0;
    bool glass=kind==scenery08::TankBack||kind==scenery08::TankFront;
    if(!wing08||(!following&&!glass&&kind!=4&&kind!=5&&kind!=6&&!vessel.dx)||!v||!count){following=false;return {};}
    for(int j=0;j<4*count;j++){
        float x=v[j].x,y=v[j].y;
        if(!(x>=-2*w&&x<=3*w&&y>=-2*h&&y<=3*h)){following=false;return {};}
        if(x<l)l=int(x);
        if(x>r)r=int(x+.5f);
        if(y<t)t=int(y);
        if(y>b)b=int(y+.5f);
        if(v[j].color[3]>alpha)alpha=v[j].color[3];
    }
    // The small counter is a composite. Its contents share a sprite atlas
    // with other draws, including the separate centred results animation.
    if(kind==scenery08::TankBack&&r>l&&b>t){
        if(l>=w&&l-w<r-l&&l-w>parkedInset)parkedInset=l-w;
        int dx=wing08-(parkedInset<wing08?parkedInset:wing08);
        vessel={l,t,r,b,dx,0,0};
        draft.side[2]=vessel;
        following=false;
        return vessel;
    }
    if(kind==scenery08::TankFront){
        Box result=vessel;vessel={};return result;
    }
    if(vessel.dx){
        // Only translate contents whose centres belong to this vessel.
        // The large result tank can be drawn between the same two layers.
        bool inside=true;
        for(int i=0;i<count;i++){
            const V* q=v+4*i;
            if(!vessel.contains((q[0].x+q[3].x)*.5+vessel.dx,
                                (q[0].y+q[3].y)*.5)){inside=false;break;}
        }
        if(inside||kind==6)return vessel;
    }
    bool button=kind==4||kind==5;
    if(button&&alpha&&t>h*.7f&&r>l&&b>t&&((kind==4&&l>w*.8f)||(kind==5&&r<w*.2f))){
        int ix=kind==4;

        int dx=ix?wing08:-wing08;
        int dy=0;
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
}
