// Single offscreen window. A display link only forwards an IMP registered by the guest.
#define GL_GLEXT_PROTOTYPES 1
#include <GLES/glext.h>
#include <android/looper.h>
#include <android/choreographer.h>
static Obj displayLink,runLoopClass,runLoop,defaultMode;
static Obj *defaultModeKey=&defaultMode;
static double contentScale=1;
static bool visible,paused,scheduled;
static P recipient;
static const char *callback;
static long interval;
static int draws,presents,callbacks;
static void playerPosition();
static bool preventIdle;
static uint64_t idleOrigin;
static void idleMode(P,const char*,bool disable){
    preventIdle=disable;idleOrigin=absoluteTime();
    printf("OFFSCREEN idle disabled=%d (pbuffer only, no device power control)\n",int(disable));
}
static int startThread(pthread_t *handle,P attr,void*(*fn)(void*),void *arg){
    uintptr_t offset=(uintptr_t)fn-(uintptr_t)guest;
    if(attr||offset<0x7aec||offset>=0xea4f4||offset%4)stop("thread signature");
    printf("pthread_create original entry=+%lx\n",offset);
    int r=pthread_create(handle,nullptr,fn,arg);
    if(r)stop("pthread_create failed");
    return r;
}
static P newLink(P,const char*,P target,const char *sel){
    if(recipient||!target)stop("display link ownership");
    for(auto &m:methods)if(!m.type&&at<P>(target,0)==guest+m.slot&&eq(m.sel,sel)&&eq(m.encoding,"v24@0:8@16")){
        recipient=target;callback=sel;retain(target);
        printf("display link registered %s IMP=+%x\n",sel,m.imp);
        return (P)&displayLink;
    }
    stop("display link signature",sel);
}
static void setInterval(P,const char*,long n){if(n!=1)stop("frame interval");interval=n;}
static P currentLoop(P,const char*){return (P)&runLoop;}
static void schedule(P,const char*,P loop,P mode){
    if(loop!=(P)&runLoop||mode!=(P)defaultModeKey||interval!=1)stop("run loop mode");
    scheduled=true;
}
static void setPause(P,const char*,bool b){paused=b;}
static bool isPaused(P,const char*){return paused;}
static const char *selector(P s){return value(s);}
static void showWindow(P,const char*){
    if(!window.first||!mainView||!view.owner)stop("window not configured");
    visible=true;puts("headless window selected");
}
static bool viewResponds(P,const char*,const char *s){
    if(eq(s,"contentScaleFactor"))return true;
    stop("view capability",s);
}
static void setFactor(P,const char*,double factor){
    if(!(factor>0&&factor<=3))stop("invalid scale");
    contentScale=factor;
}
static double getFactor(P,const char*){return contentScale;}
static bool renderStorage(P,const char*,GLenum target,P drawableObj){
    if(target!=GL_RENDERBUFFER_OES||drawableObj!=(P)&layer||view.format!=rgbaValue)stop("renderbuffer");
    int w=view.rect.w*contentScale,h=view.rect.h*contentScale;
    glRenderbufferStorageOES(target,GL_RGBA8_OES,w,h);
    if(glGetError()!=GL_NO_ERROR)stop("renderbuffer allocation");
    printf("renderbuffer %dx%d\n",w,h);return true;
}
static GLenum framebuffer(GLenum target){
    GLenum status=glCheckFramebufferStatusOES(target);
    printf("framebuffer=%x\n",status);
    if(status!=GL_FRAMEBUFFER_COMPLETE_OES)stop("framebuffer incomplete");
    return status;
}
static void elements(GLenum mode,GLsizei count,GLenum type,const void *indices){
    glDrawElements(mode,count,type,indices);
    if(glGetError()!=GL_NO_ERROR)stop("draw error");
    ++draws;
}
static bool presentBuffer(P,const char*,GLenum t){
    if(t!=GL_RENDERBUFFER_OES||eglGetCurrentContext()!=ctx)stop("present target");
    glFlush();
    static bool captured;
    if(draws&&(!captured||(presents+1)%180==0)){
        int w=view.rect.w*contentScale,h=view.rect.h*contentScale;
        if(w<=0||h<=0||w>4096||h>4096)stop("readback size");
        P pixels=obtain(size_t(w)*h*4);
        glReadPixels(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
        if(glGetError()!=GL_NO_ERROR)stop("offscreen capture");
        int folder=open(docs,O_RDONLY|O_DIRECTORY|O_NOFOLLOW);
        char label[48]="present.rgba";
        if(captured)snprintf(label,sizeof label,"frame%04d.rgba",presents+1);
        int fd=openat(folder,label,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,0600);
        if(fd<0)stop("capture destination must be fresh");
        FILE *file=fdopen(fd,"wb");
        if(!file||fwrite(pixels,4,size_t(w)*h,file)!=size_t(w)*h||fclose(file))stop("short frame");
        close(folder);discard(pixels);captured=true;
        allocationSites();
        HeapGuard lock;
        printf("readback %dx%d draws=%d file=%s live=%zu peak=%zu chunks=%zu\n",w,h,draws,label,liveBytes,peakBytes,liveChunks);
    }
    if(glGetError()!=GL_NO_ERROR)stop("offscreen GL error");
    printf("headless present=%d draws=%d\n",++presents,draws);
    return true;
}
static int observationFrames=1260;
#include "touch.hpp"
static void pulse(int64_t when,void*){
    if(!preventIdle&&absoluteTime()-idleOrigin>15000000000ull)stop("offscreen window idle");
    if(!paused&&scheduled){
        unsigned first=pending;
        deliverInput(callbacks);
        printf("vsync %lld\n",(long long)when);
        ((void(*)(P,const char*,P))sendMessage)(recipient,callback,(P)&displayLink);
        drain(first);
        ++callbacks;
        if(callbacks%30==0)playerPosition();
    }
}
static void loopProbe(){
    if(!scheduled||!visible)stop("display link inactive");
    ((void(*)(P,const char*))sendMessage)(mainView,"layoutSubviews");
    ((void(*)(P,const char*,P))sendMessage)(delegate,"applicationDidBecomeActive:",(P)&app);
    auto *looper=ALooper_prepare(ALOOPER_PREPARE_ALLOW_NON_CALLBACKS);
    auto *ch=AChoreographer_getInstance();
    if(!looper||!ch)stop("Android choreographer");
    idleOrigin=absoluteTime();
    while(callbacks<observationFrames){
        int n=callbacks;
        AChoreographer_postFrameCallback64(ch,pulse,nullptr);
        for(int attempts=0;attempts<8&&callbacks==n;++attempts){
            int rc=ALooper_pollOnce(120,nullptr,nullptr,nullptr);
            if(rc==ALOOPER_POLL_TIMEOUT||rc==ALOOPER_POLL_ERROR)stop("no Android vsync");
        }
        if(callbacks==n)stop("vsync not dispatched");
    }
    printf("LIMIT callbacks=%d presents=%d draws=%d\n",callbacks,presents,draws);
    _Exit(79);
}
