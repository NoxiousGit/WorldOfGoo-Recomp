// Diagnostic input transport. Locations are UIKit points in the offscreen view.
// Replay only raw input from the command line, never decide a hit or a transition.
struct Point {double x,y;};
struct Packet {int frame,phase;Point point;};
static Packet packets[128];
static int countPackets,nextPacket;
static Obj eventObject,touchesObject,contact;
static unsigned long mutation;
static Point currentPoint,lastPoint;
static int currentPhase;
static void parseInput(int n,char **args){
    if(n>128)stop("input capacity");
    bool held=false;
    for(int i=0;i<n;++i){
        Packet &p=packets[i];char more;
        if(sscanf(args[i],"%d:%d:%lf:%lf%c",&p.frame,&p.phase,&p.point.x,&p.point.y,&more)!=4||
           p.frame<1||(i&&packets[i-1].frame>=p.frame)||p.frame>=observationFrames||
           !(p.point.x>=0&&p.point.y>=0&&p.point.x<screen.w&&p.point.y<screen.h))stop("touch syntax or bounds");
        if((!held&&p.phase!=0)||(held&&p.phase!=1&&p.phase!=3&&p.phase!=4))stop("touch phase sequence");
        held=p.phase<3;
    }
    if(held)stop("unfinished touch sequence");
    countPackets=n;
}
static P allTouches(P,const char*){return (P)&touchesObject;}
struct Enumeration {unsigned long state;P *items;unsigned long *mutation;unsigned long reserved[5];};
static size_t enumerateContact(P,const char*,Enumeration *s,P *out,size_t capacity){
    if(!s||!out||!capacity)stop("enumeration");
    if(s->state)return 0;
    s->state=1;s->items=out;s->mutation=&mutation;
    out[0]=(P)&contact;return 1;
}
static long phaseOf(P,const char*){return currentPhase;}
static Point pointOf(P,const char *sel,P target){
    if(target!=mainView)stop("unmapped view");
    return eq(sel,"previousLocationInView:")?lastPoint:currentPoint;
}
static void deliverInput(int frame){
    if(nextPacket==countPackets||frame!=packets[nextPacket].frame)return;
    auto &p=packets[nextPacket++];
    idleOrigin=absoluteTime();
    ++mutation;
    lastPoint=p.phase?currentPoint:p.point;
    currentPoint=p.point;currentPhase=p.phase;
    const char *sel=p.phase==0?"touchesBegan:withEvent:":p.phase==1?"touchesMoved:withEvent:":
        p.phase==3?"touchesEnded:withEvent:":"touchesCancelled:withEvent:";
    printf("INPUT frame=%d phase=%d xy=%.3f,%.3f\n",frame,p.phase,p.point.x,p.point.y);
    ((void(*)(P,const char*,P,P))sendMessage)(mainView,sel,(P)&touchesObject,(P)&eventObject);
    printf("INPUT return frame=%d\n",frame);
}
