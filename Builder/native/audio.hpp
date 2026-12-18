// Service boundary. No host cue, sound id, playback trigger or schedule.
#include <AL/al.h>
#include <AL/alc.h>
#include "ima4.hpp"
static ALCdevice *openAL(const char *deviceName){
    if(deviceName||setenv("ALSOFT_DRIVERS","opensl",1))stop("ALC driver selection");
    auto *dev=alcOpenDevice(nullptr);
    if(!dev){puts("UNAVAILABLE alcOpenDevice NULL");return nullptr;}
    const char *name=alcGetString(dev,ALC_DEVICE_SPECIFIER);
    printf("alcOpenDevice %s\n",name?name:"?");
    return dev;
}
static ALCboolean setAudioContext(ALCcontext *context){
    auto ok=alcMakeContextCurrent(context);
    if(ok&&alcGetCurrentContext()!=context)stop("OpenAL context mismatch");
    if(ok&&context){
        auto *device=alcGetContextsDevice(context);
        auto *name=alcGetString(device,0x1013); // ALC_ALL_DEVICES_SPECIFIER
        if(!name||!strstr(name,"OpenSL"))stop("no OpenSL device",name?name:"");
        printf("OpenAL current renderer=%s device=%s\n",alGetString(AL_RENDERER),name);
    }
    return ok;
}
static void *procAL(ALCdevice *device,const char *name){
    if(!eq(name,"alBufferDataStatic"))stop("unqualified ALC procedure",name);
    void *p=alcGetProcAddress(device,name);
    if(!p)p=alGetProcAddress(name);
    if(!p)stop("unavailable OpenAL extension",name);
    printf("resolved OpenAL extension %s\n",name);
    return p;
}
struct AudioFile {P data; unsigned frames,channels; bool client,done;};
struct AudioFormat {double rate;unsigned id,flags,packetBytes,packetFrames,frameBytes,channels,bits,reserved;};
struct AudioBuffers {unsigned count,pad,channels,bytes;P dst;};
static_assert(sizeof(AudioFormat)==40&&sizeof(AudioBuffers)==24&&offsetof(AudioBuffers,dst)==16);
static int openAudio(P url,AudioFile **result){
    if(!result||!url||at<P>(url,0)!=(P)&urlClass)stop("audio URL");
    const char *s=urlValue(url);
    if(!present(s))stop("audio outside IPA",s);
    FILE *f=openFile(s,"rb");
    if(!f||fseek(f,0,SEEK_END))stop("audio file seek");
    long size=ftell(f);
    if(size<4096||size>32*1024*1024||fseek(f,0,SEEK_SET))stop("audio file size");
    P data=obtain(size);
    if(fread(data,1,size,f)!=size_t(size)||fclose(f))stop("audio file read");
    unsigned channels=0;
    unsigned frames=ima4::inspect(data,size,&channels);
    if(!frames)stop("unqualified audio container",s);
    auto *handle=(AudioFile*)obtain(sizeof(AudioFile));
    *handle={data,frames,channels,false,false};*result=handle;return 0;
}
static int getAudioInfo(AudioFile *file,unsigned key,unsigned *size,void *out){
    if(!file||!size||!out)stop("audio info pointers");
    if(key==0x66666d74&&*size==40){
        *(AudioFormat*)out={44100.,0x696d6134,0,34*file->channels,64,0,file->channels,0,0};
        return 0;
    }
    if(key==0x2366726d&&*size==8){*(int64_t*)out=file->frames;return 0;}
    stop("unknown audio property");
}
static int setAudioInfo(AudioFile *file,unsigned key,unsigned size,const AudioFormat *format){
    if(!file||key!=0x63666d74||size!=40||!format)stop("audio client property");
    unsigned n=file->channels;
    if(format->rate!=44100.||format->id!=0x6c70636d||format->flags!=12||format->packetBytes!=2*n||
       format->packetFrames!=1||format->frameBytes!=2*n||format->channels!=n||format->bits!=16)
        stop("audio client format");
    file->client=true;return 0;
}
static int readAudio(AudioFile *file,unsigned *frames,AudioBuffers *buffers){
    if(!file||!file->client||file->done||!frames||*frames!=file->frames||!buffers||buffers->count!=1||
       buffers->channels!=file->channels||buffers->bytes!=file->frames*file->channels*2||
       !buffers->dst||checked(buffers->dst)->bytes<buffers->bytes)stop("audio buffer layout");
    ima4::decode(file->data,file->channels,file->frames,(short*)buffers->dst);
    file->done=true;
    printf("ExtAudioFileRead frames=%u channels=%u bytes=%u\n",*frames,file->channels,buffers->bytes);
    return 0;
}
static int disposeAudio(AudioFile *file){
    if(!file)stop("missing audio file");
    discard(file->data);discard((P)file);return 0;
}
