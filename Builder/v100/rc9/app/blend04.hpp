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
    int line;
    int particle;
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
static bool compatibleInk(const Vertex04* a,const Vertex04* b){
    for(int j=0;j<4;j++){
        int aa=a[j].color[3],ab=b[j].color[3];
        if(!aa||!ab||__builtin_abs(aa-ab)>64)return false;
        for(int k=0;k<3;k++){
            int difference=int(a[j].color[k])*ab-int(b[j].color[k])*aa;
            if(__builtin_abs(int(a[j].color[k])-int(b[j].color[k]))>8&&
               __builtin_abs(difference)>8*(aa>ab?aa:ab))return false;
        }
    }
    return true;
}
static float cost(const Vertex04* a,const Vertex04* b,bool ordered=false){
    if(!compatibleInk(a,b))return 1e9f;
    float d=0;
    for(int i=0;i<4;++i){
        if(a[i].u!=b[i].u||a[i].v!=b[i].v||(!ordered&&a[i].z!=b[i].z))return 1e9f;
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
// A depth here is a sort slot, not an ID. Match a whole font submission,
// preserving repeated cells by occurrence and the current painter order.
static void line97(Frame& old,const Vertex04* src,int count,unsigned tex){
    int best=-1,budget=256;float low=1e9f,second=1e9f;
    for(int i=old.head[slot(src,tex)]-1;i>=0;i=old.quads[i].next-1){
        if(!--budget){missed+=count;return;}
        auto*q=&old.quads[i];
        if(q->line!=count||q->tex!=tex||q->used||far(q->v,src))continue;
        float total=0,dz=src[0].z-q->v[0].z;
        for(int j=0;j<count;++j){
            const auto*v=src+4*j;
            auto *u=q[j].v;
            float d=cost(u,v,true);
            if(d>=1e9f||q[j].used||!sameVisibleSide(u,v)||__builtin_fabsf(v[0].z-u[0].z-dz)>.00001f){
                total=1e9f;break;
            }
            total+=d;
        }
        if(total<low){second=low;low=total;best=i;}else if(total<second)second=total;
    }
    if(best<0||second<=low*1.25f){missed+=count;return;}
    for(int j=0;j<count;++j){
        auto& prev=old.quads[best+j];prev.used=true;++paired;
        if(low>0)++moving;
        halfway(middle+4*j,prev.v,src+4*j);
    }
}
static float distance97(const Vertex04*a,const Vertex04*b,bool fx){
    if(!fx)return cost(a,b);
    // Particles enter and leave the same cell in cohorts. Reject different
    // fade phases and long jumps, even if the old depth happens to agree.
    if(__builtin_abs(int(a->color[3])-int(b->color[3]))>16)return 1e9f;
    float d=cost(a,b,true);
    return d>4*24*24?1e9f:d;
}
// Repeated particles can pass each other. Accept a change in run length only
// if the entire shorter run has a unique ordered embedding in the longer one.
// A new emission has no past, and a retired one has no destination.
static bool sequence97(Frame& old,Vertex04* dest,const Vertex04* src,int count,unsigned tex){
    constexpr int bound=128;
    if(count>bound)return false;
    int match[bound],answer[bound],best=-1,budget=256,tries=8;
    for(int i=old.head[slot(src,tex)]-1;i>=0;i=old.quads[i].next-1){
        if(!--budget)return false;
        auto*q=&old.quads[i];int n=q->particle;
        if(n<=0||n>bound||q->tex!=tex||q->v[0].u!=src->u||q->v[0].v!=src->v)continue;
        if(!--tries)return false;
        int small=n<count?n:count,large=n<count?count:n;
        auto compatible=[&](int a,int b){
            const auto& prev=q[n<count?a:b];const auto* curr=src+4*(n<count?b:a);
            return !prev.used&&!far(prev.v,curr)&&distance97(prev.v,curr,true)<1e9f&&sameVisibleSide(prev.v,curr);
        };
        int a=0;
        for(int b=0;a<small&&b<large;b++)if(compatible(a,b)){match[a]=b;++a;}
        if(a<small)continue;
        for(int b=large-1;a>0&&b>=0;b--)if(compatible(a-1,b)){
            if(match[--a]!=b)return false;
        }
        if(best>=0||a)return false;
        best=i;
        for(int j=0;j<count;j++)answer[j]=-1;
        for(int j=0;j<small;j++)answer[n<count?match[j]:j]=n<count?j:match[j];
    }
    if(best<0)return false;
    for(int j=0;j<count;j++){
        if(answer[j]<0){++missed;continue;}
        auto& prev=old.quads[best+answer[j]];prev.used=true;++paired;
        if(distance97(prev.v,src+4*j,true)>0)++moving;
        halfway(dest+4*j,prev.v,src+4*j);
    }
    return true;
}
static void batch(const Vertex04* src,int count,unsigned tex,bool font=false,const bool* fx=nullptr){
    auto &now=bank[index],&old=bank[index^1];
    const int begin=now.n;
    __builtin_memcpy(middle,src,sizeof(Vertex04)*count*4);
    for(int k=0;k<count;++k){
        const auto* v=src+4*k;
        unsigned h=slot(v,tex);
        if(now.n==capacity){++missed;continue;}
        Quad &q=now.quads[now.n];
        __builtin_memcpy(q.v,v,sizeof q.v);q.tex=tex;q.used=false;
        q.line=font?(k==0&&begin+count<=capacity?count:-1):0;
        q.particle=0;
        q.next=now.head[h];now.head[h]=++now.n;
    }
    if(font){
        if(begin+count<=capacity)line97(old,src,count,tex);
        return;
    }
    if(fx)for(int j=0;j<count&&begin+j<now.n;){
        if(!fx[j]){++j;continue;}
        int k=j+1;
        while(k<count&&begin+k<now.n&&fx[k]&&src[4*j].u==src[4*k].u&&src[4*j].v==src[4*k].v)++k;
        now.quads[begin+j].particle=k-j;
        for(int l=j+1;l<k;l++)now.quads[begin+l].particle=-1;
        j=k;
    }
    // Mutual best association within this submission. A disappearing particle
    // cannot reserve a neighbour that has a closer current counterpart.
    for(int k=0;k<count&&begin+k<now.n;k++){
        const auto* v=src+4*k;
        int run=now.quads[begin+k].particle;
        if(run>1&&begin+count<=capacity&&sequence97(old,middle+4*k,v,run,tex)){k+=run-1;continue;}
        bool particle=run!=0;
        unsigned h=slot(v,tex);
        int best=-1,limit=256,budget=64;float low=16385.f,second=1e9f;
        for(int i=old.head[h]-1;i>=0&&limit--;i=old.quads[i].next-1){
            auto &candidate=old.quads[i];
            if(candidate.used||candidate.tex!=tex||candidate.line||bool(candidate.particle)!=particle||far(candidate.v,v))continue;
            if(!budget--){limit=-1;break;}
            float d=distance97(candidate.v,v,particle);
            if(d<low){second=low;low=d;best=i;}
            else if(d<second)second=d;
        }
        if(best<0||limit<0||(low>0&&second<low*1.25f)||!sameVisibleSide(old.quads[best].v,v)){++missed;continue;}
        if(low>0){
            bool ambiguous=false;int left=256,checkBudget=64;
            for(int j=now.head[h]-1;j>=begin&&left--;j=now.quads[j].next-1){
                if(j==begin+k||far(old.quads[best].v,now.quads[j].v))continue;
                if(!checkBudget--){ambiguous=true;break;}
                if(distance97(old.quads[best].v,now.quads[j].v,particle)<low*1.25f){ambiguous=true;break;}
            }
            if(ambiguous||left<0){++missed;continue;}
        }
        auto &previous=old.quads[best];previous.used=true;++paired;
        if(low>0)++moving;
        halfway(middle+4*k,previous.v,v);
    }
}
}
