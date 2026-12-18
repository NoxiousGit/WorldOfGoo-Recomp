#include <jni.h>
#include <android/native_window_jni.h>
#include <EGL/eglext.h>
#include "input.hpp"
static JNIEnv *renderEnv;
static jobject activity;
static void setIdlePolicy(bool disabled){
    auto cls=renderEnv->GetObjectClass(activity);
    renderEnv->CallVoidMethod(activity,renderEnv->GetMethodID(cls,"idle","(Z)V"),(jboolean)disabled);
    renderEnv->DeleteLocalRef(cls);
}
static bool sessionAvailable(){
    auto cls=renderEnv->GetObjectClass(activity);
    bool ok=renderEnv->CallBooleanMethod(activity,renderEnv->GetMethodID(cls,"hasAudioSession","()Z"));
    renderEnv->DeleteLocalRef(cls);
    return ok;
}
static pthread_mutex_t gate=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t switched=PTHREAD_COND_INITIALIZER;
static ANativeWindow *wanted;
static unsigned epoch,bound;
static bool focused,background,exiting;
static ALooper *renderLoop;
static EGLSurface windowSurface;
static EGLContext presenter;
static GLuint texture;
static int W,H,left,bottom,width,height,canvasWidth=1024;
static bool requestedFast;
#ifdef LAB
static bool trace04=true;
#endif
#include "geometry.hpp"
#ifdef AVD
#include "avd.hpp"
#endif
static Sample queue[1024];
static int queued;
static bool overflow;
static void wakeRender(){if(renderLoop)ALooper_wake(renderLoop);}
static void lifecycle(const char *sel){
    ((void(*)(P,const char*,P))sendMessage)(delegate,sel,(P)&app);
}
static void playerPosition();
// bindSurface runs inside gate. Activity.finish() calls state() and surface(null)
// on the UI thread. Do not strand either callback behind a retiring EGL owner.
static bool binding07; // render thread only
static void retirePresenter07(){
    if(!binding07)pthread_mutex_lock(&gate);
    renderLoop=nullptr;bound=epoch;queued=0;width=height=0;
    pthread_cond_broadcast(&switched);
    pthread_mutex_unlock(&gate);
}
[[noreturn]] static void lost(){
    retirePresenter07();
    LOG("EGL surface/context lost 0x%x, restart from committed preferences",eglGetError());
    auto cls=renderEnv->GetObjectClass(activity);
    renderEnv->CallVoidMethod(activity,renderEnv->GetMethodID(cls,"recover","()V"));
    // The isolated renderer normally dies via Play.onDestroy in 1.2 s.
    // Bound the fault path even if the activity cannot deliver a result.
    if(renderEnv->ExceptionCheck())renderEnv->ExceptionClear();
    sleep(6);_Exit(1);
}
// Use a texture as the color attachment. The original GL context keeps all its own state.
static void attachBuffer(GLenum target,GLenum slot,GLenum kind,GLuint name){
    if(slot!=GL_COLOR_ATTACHMENT0_OES||!name){glFramebufferRenderbufferOES(target,slot,kind,name);return;}
    GLint saved;glGetIntegerv(GL_TEXTURE_BINDING_2D,&saved);
    if(!texture)glGenTextures(1,&texture);
    glBindTexture(GL_TEXTURE_2D,texture);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,backing08(view.rect.w*contentScale),view.rect.h*contentScale*(requestedFast?2:1),0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
    glFramebufferTexture2DOES(target,slot,GL_TEXTURE_2D,texture,0);
    glBindTexture(GL_TEXTURE_2D,saved);
    if(glGetError())stop("drawable texture");
}
static void switchTo(EGLSurface s,EGLContext c){
    EGLSync fence=eglCreateSync(egl,EGL_SYNC_FENCE,nullptr);
    if(!fence)lost();
    glFlush();
    if(!eglMakeCurrent(egl,s,s,c)||!eglWaitSync(egl,fence,0))lost();
    eglDestroySync(egl,fence);
}
static uint64_t swapNs;
#if !defined(LAB) && !defined(AVD)
static constexpr bool early09=true;
#endif
#ifdef LAB
#include <sys/timerfd.h>
static bool captureBench;
static int labHz;
static bool early09=true;
extern "C" JNIEXPORT void JNICALL Java_org_worldofgoo_recomp_Play_phase09(JNIEnv*,jobject,jboolean early,jboolean detail){trace04=detail;early09=early;LOG("DETAIL92 %d",int(detail));}
#include "probe05.hpp"
extern "C" JNIEXPORT void JNICALL Java_org_worldofgoo_recomp_Bench_observe(JNIEnv* env,jclass,jint rate,jboolean trace,jstring route){
    auto s=env->GetStringUTFChars(route,nullptr);
    if(strlen(s)>=sizeof route05)stop("route size");
    strcpy(route05,s);next05=route05;
#ifdef AVD
    quick07=!strncmp(s,"quick_",6);
    if(quick07)next05+=6;
    survey05=!strncmp(next05,"walk_",5);
    if(survey05)next05+=5;
    reel07=!strcmp(next05,"reel");
    if(reel07)next05=nullptr;
#endif
    env->ReleaseStringUTFChars(route,s);
    if(rate!=0&&rate!=60&&rate!=120)stop("lab rate");
    captureBench=true;labHz=rate;trace04=trace;
}
#endif
enum class Ready04 { Empty, Middle, Endpoint };
static Ready04 ready04;
static int64_t sourceStamp04;
static void showFrame04(bool middle){
#ifdef AVD
    avShow(middle);return;
#endif
    switchTo(windowSurface,presenter);
    static const GLfloat quad[]={-1,-1,1,-1,-1,1,1,1};
    // Guard the inner boundary against bilinear sampling across the two views.
    float edge=height>768?(.5f-384.f/height)/1536.f:0.f;
    float y=middle?.5f+edge:0.f,z=middle||!requestedFast?1.f:.5f-edge;
    const GLfloat uv[]={0,y,1,y,0,z,1,z};
    glDisable(GL_DITHER);
    glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
    glViewport(left,bottom,width,height);
    glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,texture);
    GLint filter=width==backing08(canvasWidth)&&height==768?GL_NEAREST:GL_LINEAR;
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,filter);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,filter);
    glEnableClientState(GL_VERTEX_ARRAY);glVertexPointer(2,GL_FLOAT,0,quad);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);glTexCoordPointer(2,GL_FLOAT,0,uv);
    glDrawArrays(GL_TRIANGLE_STRIP,0,4);
    if(glGetError())stop("presentation");
#ifdef LAB
    if(captureBench){
        static auto stamp=(PFNEGLPRESENTATIONTIMEANDROIDPROC)eglGetProcAddress("eglPresentationTimeANDROID");
        uint64_t now=absoluteTime();
        if(!stamp||!stamp(egl,windowSurface,(now/10000)*10000+(presents+1)%10000))stop("lab frame tag");
    }
#endif
    auto before=absoluteTime();
    if(!eglSwapBuffers(egl,windowSurface)){
        pthread_mutex_lock(&gate);bool stale=epoch!=bound;pthread_mutex_unlock(&gate);
        if(!stale)lost();
    }
    swapNs=absoluteTime()-before;
    ++presents;
#ifdef LAB
    LOG("swap %d %c %llu %llu",presents,middle?'M':'E',(unsigned long long)before,(unsigned long long)absoluteTime());
#endif
    switchTo(surf,ctx);
#ifdef LAB
    if(sourceStamp04)LOG("input_to_swap_us=%lld",(long long)(absoluteTime()-sourceStamp04)/1000);
#endif
    sourceStamp04=0;
}
static bool presentBuffer(P,const char*,GLenum t){
#ifdef AVD
    if(t!=GL_RENDERBUFFER_OES||eglGetCurrentContext()!=ctx)stop("AVD target");
#else
    if(t!=GL_RENDERBUFFER_OES||eglGetCurrentContext()!=ctx||!texture)stop("present target");
#endif
    ordinal04=0;
    if(!windowSurface)return false;
    hud94::publish();
    sourceStamp04=lastSample;lastSample=0;
    if(makeMiddle){
#ifdef LAB
        LOG("pairs %d %d %d %d %d",presents+1,blend04::paired,blend04::moving,blend04::changed,blend04::missed);
#endif
        blend04::finish();strips05::finish();
        // Production and LAB schedule the same two read-only outputs. Rendering
        // finishes here. The caller can keep its normal cadence and GL state.
        glFlush();
#ifndef AVD
        // Submit M now and E on the next free vertical sync. No change to due, callbacks, or the guest clock.
        if(early09){showFrame04(true);ready04=Ready04::Endpoint;}
        else
#endif
        ready04=Ready04::Middle;

    }else showFrame04(false);
    return true;
}
static void bindSurface(){
    if(windowSurface&&windowSurface!=surf){eglDestroySurface(egl,windowSurface);windowSurface=nullptr;}
    if(wanted){
#ifdef AVD
        if(!captureBench)stop("AVD instrumented only");
        if(!strcmp(route05,"egltest")){
            if(!eglMakeCurrent(egl,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT)||!eglDestroyContext(egl,ctx))stop("AVD teardown failed");
            LOG("LAB EGL destroyed on render thread");
            lost();
        }
        windowSurface=surf;W=ANativeWindow_getWidth(wanted);H=ANativeWindow_getHeight(wanted);width=W;height=H;
#else
        if(!presenter){
            EGLint options[]={EGL_CONTEXT_CLIENT_VERSION,1,EGL_NONE};
            presenter=eglCreateContext(egl,cfg,ctx,options);
            if(!presenter)lost();
        }
        windowSurface=eglCreateWindowSurface(egl,cfg,wanted,nullptr);
        if(!windowSurface)lost();
        switchTo(windowSurface,presenter);
        if(!eglSwapInterval(egl,1)||!eglQuerySurface(egl,windowSurface,EGL_WIDTH,&W)||!eglQuerySurface(egl,windowSurface,EGL_HEIGHT,&H))lost();
        width=W; height=(W*768+backing08(canvasWidth)/2)/backing08(canvasWidth);
        if(height>H){height=H;width=(H*backing08(canvasWidth)+384)/768;}
        left=(W-width)/2;bottom=(H-height)/2;
        LOG("display %dx%d viewport %d %d %d %d",W,H,left,bottom,width,height);
        switchTo(surf,ctx);
#ifdef LAB
        LOG("CAP08 %s %s %s",glGetString(GL_RENDERER),glGetString(GL_VERSION),glGetString(GL_EXTENSIONS));
#endif
 #endif
    }
    bound=epoch;pthread_cond_broadcast(&switched);
}
#include "pulse99.hpp"
static Pulse99 vsync99;
static int64_t pulseTime;
static void pulse(int64_t when,void* data){
    if(vsync99.accept((uintptr_t)data))pulseTime=when;
}
// Finish the launch pool's ownership of decoded UIKit images only.
// Keep all other deferred releases, in order, on their original thread.
// The program retains CGImage when needed and copies pixels before releasing.
static void releaseLaunchImages05(){
#ifdef LAB
    HeapGuard guard05;auto bytes05=liveBytes,chunks05=liveChunks;unsigned count05=0;
#endif
    unsigned keep=0;
    for(unsigned i=0;i<pending;i++){
        auto item=deferred[i];
        if(item.release==releaseImage){
#ifdef LAB
            count05++;
#endif
            item.release(item.value);
        }else deferred[keep++]=item;
    }
    pending=keep;
#ifdef LAB
    LOG("POOL launch images=%u blocks=%zu bytes=%zu kept=%u",count05,chunks05-liveChunks,bytes05-liveBytes,pending);
#endif
}
static void loopProbe(){
    releaseLaunchImages05();
    if(!scheduled||!visible)stop("display link inactive");
    ((void(*)(P,const char*))sendMessage)(mainView,"layoutSubviews");
    auto *looper=ALooper_prepare(ALOOPER_PREPARE_ALLOW_NON_CALLBACKS);
    auto *ch=AChoreographer_getInstance();
    if(!looper||!ch)stop("Android choreographer");
    pthread_mutex_lock(&gate);renderLoop=looper;pthread_mutex_unlock(&gate);
#ifdef LAB
    // Headless BufferQueue has no display. Drive exactly the same pulse handler
    // from a periodic monotonic timer when a virtual output rate was requested.
    int timer=-1;
    int64_t timerDue=0,period=0;
    if(labHz){
        timer=timerfd_create(CLOCK_MONOTONIC,TFD_CLOEXEC|TFD_NONBLOCK);
        if(timer<0||ALooper_addFd(looper,timer,7,ALOOPER_EVENT_INPUT,nullptr,nullptr)<0)stop("timerfd");
        period=(1000000000LL+labHz/2)/labHz;
        itimerspec spec={{0,period},{0,period}};
        timerDue=absoluteTime();
        if(timerfd_settime(timer,0,&spec,nullptr)!=0)stop("timer start");
        LOG("LAB monotonic %d",labHz);
    }
#endif
    bool running=false,slept=false;
    int64_t due=0,previousPulse=0;int shortPulses=0;
    for(;;){
        pthread_mutex_lock(&gate);
        bool changed=bound!=epoch,quit=exiting,bg=background;
        if(changed){binding07=true;bindSurface();binding07=false;}
        bool active=focused&&wanted&&!bg&&!quit;
        static int life99=-1;static unsigned epoch99=~0u;
        int bits99=int(active)|int(paused)<<1|int(bg)<<2|int(quit)<<3;
        if(bits99!=life99||bound!=epoch99){
            LOG("LIFE99 active=%d paused=%d bg=%d epoch=%u callbacks=%d pending=%llu",int(active),int(paused),int(bg),bound,callbacks,vsync99.pending);
            life99=bits99;epoch99=bound;
        }
        Sample batch[1024];int n=queued;
        memcpy(batch,queue,n*sizeof(Sample));queued=0;
        bool cancel=overflow||changed;overflow=false;
        pthread_mutex_unlock(&gate);
        int64_t framePulse=pulseTime;pulseTime=0;
        unsigned first=pending;
        if(cancel||!active){
            vsync99.cancel();framePulse=0;
            cancelContacts();previousPulse=0;shortPulses=0;ready04=Ready04::Empty;sourceStamp04=lastSample=0;due=0;
            if(makeMiddle){blend04::reset();strips05::reset();makeMiddle=false;}
        }
        if(!active&&running){lifecycle("applicationWillResignActive:");running=false;due=0;}
        if((bg||quit)&&!slept){lifecycle("applicationDidEnterBackground:");slept=true;}
        if(quit){drain(first);_Exit(0);}
        if(active&&!running){lifecycle("applicationDidBecomeActive:");running=true;slept=false;}
        if(active&&!paused){
            if(!cancel)for(int i=0;i<n;++i){
#if defined(LAB) && !defined(AVD)
                auto pop09=absoluteTime();
#endif
                dispatchInput(batch[i]);
#if defined(LAB) && !defined(AVD)
                LOG("FLOW09 %d %d %lld %llu %llu",callbacks,batch[i].phase,(long long)batch[i].at,(unsigned long long)pop09,(unsigned long long)absoluteTime());
#endif
            }
            if(framePulse){
                auto interval=framePulse-previousPulse;
                if(previousPulse&&interval>6000000&&interval<10500000){
                    if(shortPulses<8)++shortPulses;
                }else if(interval>22000000||shortPulses<4)shortPulses=0;
                else shortPulses-=2;
                previousPulse=framePulse;
            }
            if(framePulse&&framePulse+2000000>=due){
                // A missed half slot never delays or replaces the next application callback.
                bool enable=requestedFast&&shortPulses>=4;

                // If a midpoint was missed, preserve the newest original and drop
                // the stale midpoint. Never catch up by ticking the game twice.
#ifndef AVD
                if(early09&&ready04==Ready04::Endpoint)ready04=Ready04::Empty;
#endif
                if(enable&&ready04!=Ready04::Empty)showFrame04(false);
                if(makeMiddle!=enable||ready04==Ready04::Middle){blend04::reset();strips05::reset();}
                makeMiddle=enable;ready04=Ready04::Empty;
                due=(!due||framePulse>due+8000000?framePulse:due)+16666667;
                uint64_t start=absoluteTime();swapNs=0;
                ((void(*)(P,const char*,P))sendMessage)(recipient,callback,(P)&displayLink);
                ++callbacks;
#ifdef LAB
                probe05();
#if !defined(AVD)
                struct Mark{int n,p;long long pulse;unsigned long long begin,end,wait;};
                static Mark timings[128];
                timings[callbacks%128]={callbacks,presents,(long long)framePulse,start,absoluteTime(),swapNs};
                if(!(callbacks%16))for(int j=callbacks-15;j<=callbacks;j++){
                    auto&m=timings[j%128];
                    LOG("tick %d %d %lld %llu %llu %llu",m.n,m.p,m.pulse,m.begin,m.end,m.wait);
                }
#else
                LOG("tick %d %d %lld %llu %llu %llu",callbacks,presents,(long long)framePulse,(unsigned long long)start,(unsigned long long)absoluteTime(),(unsigned long long)swapNs);
#endif
                if(callbacks%180==0){playerPosition();HeapGuard lock;LOG("heap %zu %zu %zu scratch %lu %lu",liveBytes,peakBytes,liveChunks,reclaimed,returnedBytes);}
#else
                (void)start;(void)playerPosition;
#endif
            }
#ifndef AVD
            else if(framePulse&&early09&&ready04==Ready04::Endpoint){
                showFrame04(false);ready04=Ready04::Empty;
            }
#endif
            else if(framePulse&&ready04==Ready04::Middle){
                showFrame04(true);ready04=Ready04::Endpoint;
            }
#ifdef LAB
            if(timer<0)
#endif
            if(!vsync99.pending){
                auto token=vsync99.arm(absoluteTime());
                AChoreographer_postFrameCallback64(ch,pulse,(void*)(uintptr_t)token);
            }
        }
        drain(first);
        // A callback can also be dispatched while EGL is working. Preserve it
        // for the next iteration instead of clearing it before an infinite wait.
        int wake=ALooper_pollOnce(pulseTime?0:active&&!paused?100:-1,nullptr,nullptr,nullptr);
        if(active&&!paused&&vsync99.overdue(absoluteTime())){
            vsync99.cancel();
            static unsigned reports99;
            if(reports99++<8)LOG("WAKE99 rearm without input callbacks=%d",callbacks);
        }
        if(wake==ALOOPER_POLL_ERROR)stop("poll");
#ifdef LAB
        if(wake==7&&timer>=0){
            uint64_t expirations=0;
            if(read(timer,&expirations,sizeof expirations)!=sizeof expirations)stop("timer read");
            timerDue+=expirations*period;pulseTime=timerDue;
        }
#endif

    }
}
