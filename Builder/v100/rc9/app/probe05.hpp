#ifndef LAB
#error Never ship scene probes
#endif
static char route05[900],*next05;
static int lastRequest05;
static const char* level05(P level){
    P mgr=at<P>(guest,0x1289e0);
    if(!mgr||!level)return "-";
    P p=at<P>(mgr,0x10);
    for(int i=0;p&&i<32;i++){
        P key=at<P>(p,0x20);
        if(key==level)return (const char*)strptr(p+0x28);
        p=at<P>(p,(uintptr_t)key<(uintptr_t)level?8:0);
    }
    return "?";
}
static bool surveyWindow08(){
#ifdef AVD
    return survey05;
#else
    return false;
#endif
}
static void probe05(){
    P w=at<P>(guest,0x128a68);
    if(!w)return;
    P model=at<P>(w,16);
    if(!model)return;
    auto st=at<unsigned>(model,0x18);
    int off=st==1?0xb0:st==3?0xc0:st==4||st==5?0xb8:0;
    P level=off?at<P>(model,off):nullptr;
    auto n=at<uint64_t>(model,0x128);
    bool busy=at<P>(model,0xf8)!=nullptr;
    if(callbacks%15==0||(!busy&&!n&&level&&surveyWindow08())){
        auto name=level05(level);
        LOG("OBS f=%d p=%d tick=%u state=%u name=%s queue=%llu wait=%d",callbacks,presents,at<unsigned>(w,0x7c),st,name,(unsigned long long)n,int(busy));
        P scene=level?at<P>(level,0x178):nullptr;
        if(scene){
            P camera=at<P>(scene,0x20);
            if(camera&&!at<P>(camera,0x28))LOG("CAM f=%d name=%s center=%.5f,%.5f scale=%.6f zoom=%.6f,%.6f",callbacks,name,
                at<float>(camera,0x18)+at<float>(camera,0xd0),at<float>(camera,0x1c)+at<float>(camera,0xd4),
                canvasWidth/(2*at<float>(camera,0x70)*at<float>(camera,0xb0)),at<float>(camera,0xa4),at<float>(camera,0xa8));
            P world=at<P>(scene,0xe0);
            P ode=world?at<P>(world,8):nullptr;
            if(ode&&st==3&&!level[0x5e0]){
                unsigned count=at<unsigned>(ode,0x10),seen=0;unsigned long long h=14695981039346656037ull;
                P b=at<P>(ode,0);
                while(b&&seen<count&&seen<5000&&at<P>(b,0)==ode){
                    for(int j=0;j<8;++j)h=(h^at<unsigned>(b,j<2?0xb8+j*4:0xf8+(j-2)*4))*1099511628211ull;
                    ++seen;b=at<P>(b,8);
                }
                LOG("WORLD f=%d name=%s bodies=%u seen=%u hash=%016llx",callbacks,name,count,seen,h);
            }
        }
    }
    if(!level||n||busy||callbacks<510||callbacks-lastRequest05<245)return;
#ifdef AVD
    if(survey05){
        static int entered;
        if(entered==0)entered=callbacks;
        int t=callbacks-entered;
        if(t==0||t==36||t==72){
            int id=(still05+1)*100+t;
            LOG("VIEW id=%d f=%d name=%s",id,callbacks,level05(level));
            if(st==3)avRead(false,id);
        }
        if(t<72)return;
        entered=0;
        if(__atomic_load_n(&done05,__ATOMIC_ACQUIRE))return;
        if(still05>=16)stop("survey budget");
        LOG("SCAN id=%d f=%d p=%d name=%s state=%u",++still05,callbacks,presents,level05(level),st);

        if(!next05||!*next05){__atomic_store_n(&done05,true,__ATOMIC_RELEASE);return;}
    }
#endif
    if(!next05||!*next05)return;
    char* cmd=next05;
    next05=strchr(cmd,',');if(next05)*next05++=0;
    lastRequest05=callbacks;
    P controller=at<P>(w,0x18);
    alignas(8) byte name[24]{};
    if(strlen(cmd)>60||!controller)stop("LAB route");
    initString(name,(P)cmd,strlen(cmd));
    LOG("REQUEST f=%d p=%d cmd=%s state=%u",callbacks,presents,cmd,st);
    if(!strncmp(cmd,"island",6)&&strlen(cmd)==7&&cmd[6]>='1'&&cmd[6]<='5')
        ((void(*)(P,P,P,P))(guest+0x744ac))(controller+0xd0,name,nullptr,nullptr);
    else if((st==4||st==5||st==3)&&((P(*)(P,P))(guest+0x2907c))(model+0x58,name))
    {
        P entry=((P(*)(P,P))(guest+0x2907c))(model+0x58,name);
        ((void(*)(P,P,int))(guest+0x4a18c))(model,entry+8,0);
    }
    else LOG("LAB no matching level request");
    if(name[23]&128)discard(at<P>(name,0));
}
