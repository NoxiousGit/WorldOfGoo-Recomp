#pragma once
// Screen-space samples from client arrays. Never write into the application's buffers.
// No physical object, timer, camera or touch state is held in this presenter.
struct Vertex04 {float x,y,z; unsigned char color[4]; float u,v; unsigned extra;};
static_assert(sizeof(Vertex04)==28);
namespace blend04 {
constexpr int maxBatch=1500, capacity=4096, buckets=2048;
struct Quad {
    Vertex04 v[4];
    unsigned tex;
    int next;
    bool used;
};
struct Frame {
    Quad quads[capacity];
    int head[buckets],n;
    void clear(){__builtin_memset(head,0,sizeof head);n=0;}
};
static Frame bank[2];
static int index;
static Vertex04 middle[4*maxBatch];
static int paired,moving,changed,missed;
// UV coordinates do not denote the same image after atlas storage is replaced.
static void invalidate(unsigned tex){
    if(!tex)return;
    for(auto& f:bank)for(int i=0;i<f.n;i++)if(f.quads[i].tex==tex)f.quads[i].used=true;
}
static bool sameVisibleSide(const Vertex04* a,const Vertex04* b){
    unsigned aMax=0,bMax=0;
    for(int i=0;i<4;i++){aMax|=a[i].color[3];bMax|=b[i].color[3];}
    if(!aMax||!bMax)return false;
    for(int k=0;k<2;k++){
        auto area=[k](const Vertex04*v){return (v[k+1].x-v[k].x)*(v[k+2].y-v[k].y)-(v[k+1].y-v[k].y)*(v[k+2].x-v[k].x);};
        if(area(a)*area(b)<0.f)return false;
    }
    return true;
}
static void finish(){
    index^=1;bank[index].clear();paired=moving=changed=missed=0;
}
static void reset(){finish();bank[index^1].clear();}
static unsigned slot(const Vertex04* v,unsigned tex){
    unsigned x,y;
    __builtin_memcpy(&x,&v[0].u,4);__builtin_memcpy(&y,&v[2].v,4);
    return ((x*0x85ebca6bu+y*0x9e3779b9u+tex*0xc2b2ae35u)>>21);
}
static float square(float z){return z*z;}
// Hundreds of sprites can share the same atlas coordinates. Reject only
// vertices already outside the existing 64 px gate. Keep the old fine
// comparison cap and reject ambiguous or truncated searches entirely.
static bool far(const Vertex04* a,const Vertex04* b){
    float dx=a[0].x-b[0].x,dy=a[0].y-b[0].y;
    return dx*dx+dy*dy>4096.f;
}
static float cost(const Vertex04* a,const Vertex04* b){
    float d=0;
    for(int i=0;i<4;++i){
        if(a[i].u!=b[i].u||a[i].v!=b[i].v||a[i].z!=b[i].z)return 1e9f;
        float e=square(a[i].x-b[i].x)+square(a[i].y-b[i].y);
        if(!(e<=4096))return 1e9f;
        d+=e;
    }
    return d;
}
static void halfway(Vertex04* dest,const Vertex04* a,const Vertex04* b){
    float ax=0,ay=0,bx=0,by=0;
    for(int j=0;j<4;j++){ax+=a[j].x*.25f;ay+=a[j].y*.25f;bx+=b[j].x*.25f;by+=b[j].y*.25f;}
    bool different=false;
    for(int j=0;j<4;j++){
        auto &v=dest[j];const auto &p=a[j],&q=b[j];
        float ux=p.x-ax,uy=p.y-ay,vx=q.x-bx,vy=q.y-by;
        float la=ux*ux+uy*uy,lb=vx*vx+vy*vy,dp=ux*vx+uy*vy;
        v.x=(p.x+q.x)*.5f;v.y=(p.y+q.y)*.5f;
        // Rigid arcs keep the radius. Non-rigid shapes interpolate per corner.
        if(la>1.f&&__builtin_fabsf(la-lb)<la*.001f&&dp>.5f*la&&dp<.99999f*la){
            float k=__builtin_sqrtf((la+lb)*.5f/(la+lb+2.f*dp));
            v.x=(ax+bx)*.5f+(ux+vx)*k;v.y=(ay+by)*.5f+(uy+vy)*k;
        }
        for(int c=0;c<4;c++){
            v.color[c]=(unsigned(p.color[c])+q.color[c]+1)>>1;
            different|=v.color[c]!=q.color[c];
        }
        different|=v.x!=q.x||v.y!=q.y;
    }
    changed+=different;
}
static void batch(const Vertex04* src,int count,unsigned tex){
    auto &now=bank[index],&old=bank[index^1];
    const int begin=now.n;
    __builtin_memcpy(middle,src,sizeof(Vertex04)*count*4);
    for(int k=0;k<count;++k){
        const auto* v=src+4*k;
        unsigned h=slot(v,tex);
        if(now.n==capacity){++missed;continue;}
        Quad &q=now.quads[now.n];
        __builtin_memcpy(q.v,v,sizeof q.v);q.tex=tex;q.used=false;
        q.next=now.head[h];now.head[h]=++now.n;
    }
    // Mutual best association within this submission. A disappearing particle
    // cannot reserve a neighbour that has a closer current counterpart.
    for(int k=0;k<count&&begin+k<now.n;k++){
        const auto* v=src+4*k;
        unsigned h=slot(v,tex);
        int best=-1,limit=256,budget=64;float low=16385.f,second=1e9f;
        for(int i=old.head[h]-1;i>=0&&limit--;i=old.quads[i].next-1){
            auto &candidate=old.quads[i];
            if(candidate.used||candidate.tex!=tex||far(candidate.v,v))continue;
            if(!budget--){limit=-1;break;}
            float d=cost(candidate.v,v);
            if(d<low){second=low;low=d;best=i;}
            else if(d<second)second=d;
        }
        if(best<0||limit<0||(low>0&&second<low*1.25f)||!sameVisibleSide(old.quads[best].v,v)){++missed;continue;}
        if(low>0){
            bool ambiguous=false;int left=256,checkBudget=64;
            for(int j=now.head[h]-1;j>=begin&&left--;j=now.quads[j].next-1){
                if(j==begin+k||far(old.quads[best].v,now.quads[j].v))continue;
                if(!checkBudget--){ambiguous=true;break;}
                if(cost(old.quads[best].v,now.quads[j].v)<low*1.25f){ambiguous=true;break;}
            }
            if(ambiguous||left<0){++missed;continue;}
        }
        auto &previous=old.quads[best];previous.used=true;++paired;
        if(low>0)++moving;
        halfway(middle+4*k,previous.v,v);
    }
}
}
