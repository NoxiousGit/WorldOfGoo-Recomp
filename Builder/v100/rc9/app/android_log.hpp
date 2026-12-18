#include <stdarg.h>
static int platformPrint(const char *format,...){
    va_list a;va_start(a,format);
    int n=vsnprintf(nullptr,0,format,a);va_end(a);
#ifdef LAB
    if(!strncmp(format,"UIImage ",8)||!strncmp(format,"fopen ",6)||!strncmp(format,"[t=",3)||!strcmp(format,"%s")||!strncmp(format,"msg ",4)||!strncmp(format,"property ",9)||!strncmp(format,"LC_MAIN",7)||
       !strncmp(format,"NSUserDefaults",14)||!strncmp(format,"AVAudioPlayer",13)||
       !strncmp(format,"display link",12)||!strncmp(format,"OpenAL",6)||!strncmp(format,"NSLog",5)){
        va_start(a,format);__android_log_vprint(ANDROID_LOG_INFO,"GooNative",format,a);va_end(a);
    }
#endif
    return n;
}
static int platformLine(const char *s){
#ifdef LAB
    LOG("%s",s);
#endif
    return 0;
}
#define printf platformPrint
#define puts platformLine
