#define JNI(fn) extern "C" JNIEXPORT void JNICALL Java_org_worldofgoo_recomp_Play_##fn
JNI(boot)(JNIEnv *env,jobject self,jstring bundleDir,jstring domain,jstring language,jstring country,jint canvas,jboolean fastMode){
    if(canvas < -1024 && canvas>=-2048 && !(canvas&1)){wing08=(-canvas-1024)/2;canvas=1024;}
    if(canvas<1024||canvas>2048)stop("canvas");
    canvasWidth=canvas;
    requestedFast=fastMode;
#ifdef AVD
    avDouble=fastMode;
#endif
    char logical[16];snprintf(logical,sizeof logical,"%d",canvasWidth);
    hd06::owner08=pthread_self();hd06::thread=env;renderEnv=env;activity=self;
    char *args[]={(char*)"app",(char*)env->GetStringUTFChars(bundleDir,nullptr),(char*)env->GetStringUTFChars(domain,nullptr),
        (char*)env->GetStringUTFChars(language,nullptr),logical,(char*)"768",(char*)"1212",(char*)"1",(char*)"1",
        (char*)env->GetStringUTFChars(country,nullptr),nullptr};
    launch(10,args);
    stop("unexpected exit");
}
JNI(surface)(JNIEnv *env,jobject,jobject surface){
    pthread_mutex_lock(&gate);
    if(wanted)ANativeWindow_release(wanted);
    wanted=surface?ANativeWindow_fromSurface(env,surface):nullptr;
    ++epoch;wakeRender();
    if(!wanted&&renderLoop){
        timespec ts;clock_gettime(CLOCK_REALTIME,&ts);ts.tv_sec+=1;
        while(bound!=epoch&&pthread_cond_timedwait(&switched,&gate,&ts)==0){}
    }
    pthread_mutex_unlock(&gate);
}
JNI(state)(JNIEnv*,jobject,jboolean focus,jboolean bg,jboolean quit){
    pthread_mutex_lock(&gate);focused=focus;background=bg;exiting|=quit;wakeRender();pthread_mutex_unlock(&gate);
}
JNI(sample)(JNIEnv*,jobject,jint id,jint phase,jfloat x,jfloat y,jlong stamp){
#if defined(LAB) && !defined(AVD)
    auto in09=absoluteTime();
#endif
    pthread_mutex_lock(&gate);
    if(wanted&&focused&&bound==epoch&&width&&height){
        if(queued==1024)overflow=true;
        else {
            double u=(double(x)-left)*backing08(canvasWidth)/width-wing08;
            // Decorative margins don't extend the touch domain. Cancel, never drop there.
            if(wing08&&(u<0||u>=canvasWidth)&&phase)phase=4;
            queue[queued++]={id,phase,{u,(y-(H-bottom-height))*768./height},stamp};
#if defined(LAB) && !defined(AVD)
            LOG("QUEUE09 %lld %llu %d",(long long)stamp,(unsigned long long)in09,queued);
#endif
        }
        wakeRender();
    }
    pthread_mutex_unlock(&gate);
}
