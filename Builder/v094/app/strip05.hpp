#pragma once
// Untextured triangle strips use separate position and colour arrays. The
// inactive UV fields can be uninitialized. Only sample defined attributes.
namespace strips05 {
constexpr int cap=6000;
struct Line{float x,y,z;unsigned char rgba[4];};
struct Path{int start,count,draw;};
struct Snapshot{Line v[cap];Path path[128];int n,paths;};
static Snapshot history[2];
static int part;
static void finish(){part^=1;history[part].n=history[part].paths=0;}
static void reset(){finish();finish();}
static float cross(Line a,Line b,Line c){return (b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);}
static bool midpoint(const Vertex04 *pos,const unsigned char *color,int count,int draw){
    auto &now=history[part],&old=history[part^1];
    if(count<3||count>cap-now.n||now.paths>=128)return false;
    int k=now.paths++;
    now.path[k]={now.n,count,draw};
    auto *b=now.v+now.n;now.n+=count;
    for(int j=0;j<count;j++){
        __builtin_memcpy(&b[j],&pos[j],12);
        __builtin_memcpy(b[j].rgba,color+28*j,4);
    }
    if(k>=old.paths||old.path[k].count!=count||old.path[k].draw!=draw)return false;
    const auto *a=old.v+old.path[k].start;
    for(int j=0;j<count;j++){
        float dx=b[j].x-a[j].x,dy=b[j].y-a[j].y;
        if(a[j].z!=b[j].z||!(dx*dx+dy*dy<=4096.f))return false;
        if(j>1&&cross(a[j-2],a[j-1],a[j])*cross(b[j-2],b[j-1],b[j])<0)return false;
    }
    bool diff=false;
    for(int j=0;j<count;j++){
        auto& v=blend04::middle[j];
        v.x=(a[j].x+b[j].x)*.5f;v.y=(a[j].y+b[j].y)*.5f;v.z=b[j].z;
        diff|=v.x!=b[j].x||v.y!=b[j].y;
        for(int c=0;c<4;c++){
            v.color[c]=(unsigned(a[j].rgba[c])+b[j].rgba[c]+1)>>1;
            diff|=v.color[c]!=b[j].rgba[c];
        }
    }
    return diff;
}
}
