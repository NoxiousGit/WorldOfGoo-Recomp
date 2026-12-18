// All UI phase and location decisions are supplied by Android. No hit-testing.
struct Point {double x,y;};
struct Sample {int id,phase;Point xy;int64_t at;bool visibleExtension=false;};
struct Contact {Obj object;Point now,previous;int phase;bool down;};
static Contact fingers[32];
static Obj eventObject,touchesObject,changes;
static unsigned long mutation;
static P allTouches(P,const char*){return (P)&touchesObject;}
struct Enumeration {unsigned long state;P *items;unsigned long *mutation;unsigned long reserved[5];};
static size_t enumerateContact(P collection,const char*,Enumeration *s,P *out,size_t cap){
    if(!s||!out||!cap)stop("touch enumeration");
    s->items=out;s->mutation=&mutation;size_t n=0;
    while(s->state<32&&n<cap){
        auto &c=fingers[s->state++];
        if(c.down&&(collection==(P)&touchesObject||c.phase!=2))out[n++]=(P)&c;
    }
    return n;
}
static long phaseOf(P p,const char*){return ((Contact*)p)->phase;}
static Point pointOf(P p,const char *sel,P target){
    if(target!=mainView)stop("unmapped view");
    auto *c=(Contact*)p;
    return eq(sel,"previousLocationInView:")?c->previous:c->now;
}
static uintptr_t contactMethod(P self,const char *sel){
    if(self==(P)&changes&&eq(sel,"countByEnumeratingWithState:objects:count:"))return (uintptr_t)enumerateContact;
    if((uintptr_t)self-(uintptr_t)fingers>=sizeof fingers)return 0;
    if(eq(sel,"phase"))return (uintptr_t)phaseOf;
    if(eq(sel,"previousLocationInView:")||eq(sel,"locationInView:"))return (uintptr_t)pointOf;
    return 0;
}
static int64_t lastSample;
static void dispatchInput(Sample p){
    bool held=false;
    for(auto &f:fingers)if(f.down){held=true;f.phase=2;}
    if(p.id<0||p.id>=32)return;
    auto &c=fingers[p.id];
    if(!p.phase){
        if(c.down||(!view.multiple&&held)||(!p.visibleExtension&&(p.xy.x<0||p.xy.y<0||p.xy.x>=screen.w||p.xy.y>=screen.h)))return;
        c.down=true;
    }else if(!c.down)return;
    if(p.phase==4)p.xy=c.now;
    c.previous=p.phase?c.now:p.xy;c.now=p.xy;c.phase=p.phase;
    ++mutation;
    const char *sel=!p.phase?"touchesBegan:withEvent:":p.phase==1?"touchesMoved:withEvent:":
        p.phase==3?"touchesEnded:withEvent:":"touchesCancelled:withEvent:";
#ifdef LAB
    LOG("raw frame=%d id=%d phase=%d xy=%.2f,%.2f multi=%d",callbacks,p.id,p.phase,p.xy.x,p.xy.y,view.multiple);
#endif
    lastSample=p.at;
    ((void(*)(P,const char*,P,P))sendMessage)(mainView,sel,(P)&changes,(P)&eventObject);
    if(p.phase>=3)c.down=false;
}
static void cancelContacts(){
    for(int i=0;i<32;++i)if(fingers[i].down)dispatchInput({i,4,fingers[i].now,0});
}
