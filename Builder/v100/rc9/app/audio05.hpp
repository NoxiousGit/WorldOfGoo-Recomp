// ALC has a process-wide current context. An asset worker can reach AL
// while activation on the render thread is still replacing that context.
// Serialize only the AL boundary with context changes. No error is consumed here.
static pthread_mutex_t audioGate=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t audioReady=PTHREAD_COND_INITIALIZER;
static pthread_t contextOwner;
static bool haveOwner;
static ALCboolean switchAudio05(ALCcontext *ctx05){
    pthread_mutex_lock(&audioGate);
    auto ok=setAudioContext(ctx05);
    if(ok){
        contextOwner=pthread_self();haveOwner=true;
        if(ctx05)pthread_cond_broadcast(&audioReady);
    }
    pthread_mutex_unlock(&audioGate);
    return ok;
}
struct AlBoundary05{
    AlBoundary05(){
        pthread_mutex_lock(&audioGate);
        if(haveOwner&&!pthread_equal(contextOwner,pthread_self())&&!alcGetCurrentContext()){
            timespec ts;clock_gettime(CLOCK_REALTIME,&ts);ts.tv_sec+=2;
            LOG("AL worker awaiting current context");
            while(!alcGetCurrentContext()&&pthread_cond_timedwait(&audioReady,&audioGate,&ts)==0){}
            LOG("AL worker context ready=%d",int(alcGetCurrentContext()!=nullptr));
        }
    }
    ~AlBoundary05(){pthread_mutex_unlock(&audioGate);}
};
template<class R,class... Args> struct AlGate05 {
    template<R (*op)(Args...)> static R call(Args... args){AlBoundary05 guard;return op(args...);}
};
template<class R,class... Args> static AlGate05<R,Args...> gateType05(R (*)(Args...));
#define AUDIO05(f) decltype(gateType05(f))::call<f>
