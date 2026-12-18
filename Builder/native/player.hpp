// AVAudioPlayer subset for local audio files. The guest owns URLs, loops and playback.
#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>
static Obj playerClass;
static SLObjectItf audioEngine,audioMix;
static SLEngineItf engineInterface;
struct Player {P isa;SLObjectItf object;SLPlayItf play;SLSeekItf seek;SLVolumeItf gain;int fd;};
static void slcheck(SLresult rc,const char *what){
    if(rc!=SL_RESULT_SUCCESS){printf("OpenSL result=%u\n",rc);stop("AVAudioPlayer",what);}
}
static Player *observed;
static void playerPosition(){
    if(!observed)return;
    SLmillisecond ms=0;
    auto play=observed->play;
    SLresult rc=(*play)->GetPosition(play,&ms);
    printf("AVAudioPlayer observed rc=%u position_ms=%u\n",rc,ms);
}
static P newPlayer(P,const char*){
    auto *p=(Player*)obtain(sizeof(Player));p->isa=(P)&playerClass;p->fd=-1;return (P)p;
}
static P initPlayer(P obj,const char*,P url,P *err){
    Player *p=(Player*)obj;
    if(p->object||!url||at<P>(url,0)!=(P)&urlClass||!err||*err)stop("audio player initializer");
    const char *file=urlValue(url);
    if(!present(file))stop("missing audio input");
    p->fd=open(file,O_RDONLY|O_CLOEXEC|O_NOFOLLOW);
    struct stat st;
    if(p->fd<0||fstat(p->fd,&st)||!S_ISREG(st.st_mode))stop("AVAudioPlayer file access");
    if(!audioEngine){
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
        slcheck(slCreateEngine(&audioEngine,0,nullptr,0,nullptr,nullptr),"engine");
#pragma clang diagnostic pop
        slcheck((*audioEngine)->Realize(audioEngine,SL_BOOLEAN_FALSE),"activate engine");
        slcheck((*audioEngine)->GetInterface(audioEngine,SL_IID_ENGINE,&engineInterface),"SL engine interface");
        slcheck((*engineInterface)->CreateOutputMix(engineInterface,&audioMix,0,nullptr,nullptr),"output");
        slcheck((*audioMix)->Realize(audioMix,SL_BOOLEAN_FALSE),"activate output");
    }
    SLDataLocator_AndroidFD fd{SL_DATALOCATOR_ANDROIDFD,p->fd,0,st.st_size};
    SLDataFormat_MIME mime{SL_DATAFORMAT_MIME,nullptr,SL_CONTAINERTYPE_UNSPECIFIED};
    SLDataSource source{&fd,&mime};
    SLDataLocator_OutputMix locator{SL_DATALOCATOR_OUTPUTMIX,audioMix};
    SLDataSink sink{&locator,nullptr};
    SLInterfaceID requested[]={SL_IID_SEEK,SL_IID_VOLUME};
    SLboolean required[]={SL_BOOLEAN_TRUE,SL_BOOLEAN_TRUE};
    slcheck((*engineInterface)->CreateAudioPlayer(engineInterface,&p->object,&source,&sink,2,requested,required),"create player");
    slcheck((*p->object)->Realize(p->object,SL_BOOLEAN_FALSE),"activate player");
    slcheck((*p->object)->GetInterface(p->object,SL_IID_PLAY,&p->play),"SL play interface");
    slcheck((*p->object)->GetInterface(p->object,SL_IID_SEEK,&p->seek),"SL seek interface");
    slcheck((*p->object)->GetInterface(p->object,SL_IID_VOLUME,&p->gain),"SL volume interface");
    printf("AVAudioPlayer source %s\n",file);
    return obj;
}
static void loops(P obj,const char*,long n){
    auto s=((Player*)obj)->seek;
    if(n!=0&&n!=-1)stop("finite repeat count unsupported");
    slcheck((*s)->SetLoop(s,n==-1,0,SL_TIME_UNKNOWN),"loop");
    printf("AVAudioPlayer loops=%ld\n",n);
}
static bool startPlayer(P obj,const char*){
    auto play=((Player*)obj)->play;
    SLuint32 state;
    slcheck((*play)->SetPlayState(play,SL_PLAYSTATE_PLAYING),"play");
    slcheck((*play)->GetPlayState(play,&state),"play state");
    if(state!=SL_PLAYSTATE_PLAYING)stop("player not started");
    observed=(Player*)obj;
    puts("AVAudioPlayer play requested, SL_PLAYSTATE_PLAYING");
    return true;
}
static void changePlayer(P obj,const char *sel){
    auto play=((Player*)obj)->play;
    slcheck((*play)->SetPlayState(play,eq(sel,"stop")?SL_PLAYSTATE_STOPPED:SL_PLAYSTATE_PAUSED),"state");
}
static void gainPlayer(P obj,const char*,float v){
    auto gain=((Player*)obj)->gain;
    if(!(v>=0&&v<=1))stop("AVAudioPlayer volume");
    slcheck((*gain)->SetVolumeLevel(gain,v>0?SLmillibel(fmax(-9600.,round(2000.*log10(v)))):SL_MILLIBEL_MIN),"volume");
}
static void releasePlayer(P obj,const char*){
    auto *p=(Player*)obj;
    if(p==observed)observed=nullptr;
    if(p->object)(*p->object)->Destroy(p->object);
    if(p->fd>=0)close(p->fd);
    discard(obj);
}
