// LAB only, one physical EGL pbuffer. No offscreen nesting.
#ifndef LAB
#error AVD is a diagnostic target
#endif
static GLuint avFrame,avDepth,avColor,avRender,avNext;
static void avGen(GLsizei n,GLuint*p){if(n!=1||!p)stop("AVD drawable count");*p=++avNext;}
static void avBindF(GLenum t,GLuint n){
    if(t!=GL_FRAMEBUFFER_OES||!n||(avFrame&&n!=avFrame))stop("AVD single drawable");
    avFrame=n;
}
static void avBindR(GLenum t,GLuint n){
    if(t!=GL_RENDERBUFFER_OES||!n||n>avNext)stop("AVD binding");
    avRender=n;
}
static int avDim(EGLint key){
    EGLint d;
    if(!eglQuerySurface(egl,surf,key,&d))stop("AVD size");
    return d;
}
static void avParam(GLenum t,GLenum param,GLint*v){
    if(!avRender||t!=GL_RENDERBUFFER_OES)stop("AVD query");
    if(param==GL_RENDERBUFFER_WIDTH_OES)*v=avDim(EGL_WIDTH)-2*wing08;
    else if(param==GL_RENDERBUFFER_HEIGHT_OES)*v=avDim(EGL_HEIGHT)/(avDouble?2:1);
    else stop("AVD parameter");
}
static void avAttach(GLenum t,GLenum slot,GLenum k,GLuint n){
    if(!avFrame||t!=GL_FRAMEBUFFER_OES||k!=GL_RENDERBUFFER_OES||n!=avRender)stop("AVD attachment");
    if(slot==GL_COLOR_ATTACHMENT0_OES)avColor=n;
    else if(slot==GL_DEPTH_ATTACHMENT_OES)avDepth=n;
    else stop("AVD format");
}
static void avDepthStore(GLenum t,GLenum f,GLsizei w,GLsizei h){
    if(t!=GL_RENDERBUFFER_OES||f!=GL_DEPTH_COMPONENT16_OES||avDim(EGL_WIDTH)!=backing08(w)||avDim(EGL_HEIGHT)!=h*(avDouble?2:1))stop("AVD depth request");
}
static void avDiscard(GLenum t,GLsizei n,const GLenum*){if(t!=GL_FRAMEBUFFER_OES||n<0)stop("AVD discard");}
static void avDrop(GLsizei n,const GLuint*p){if(n!=1||!p||*p)stop("AVD drawable lifetime");}
static GLenum avCheck(GLenum t){
    GLint c[5];int j=0;
    GLenum keys[]={GL_RED_BITS,GL_GREEN_BITS,GL_BLUE_BITS,GL_ALPHA_BITS,GL_DEPTH_BITS};
    for(auto k:keys)glGetIntegerv(k,c+j++);
    LOG("AVD drawable %dx%d rgba=%d,%d,%d,%d depth=%d names=%u,%u,%u GL=%s",avDim(EGL_WIDTH),avDim(EGL_HEIGHT),c[0],c[1],c[2],c[3],c[4],avFrame,avColor,avDepth,glGetString(GL_RENDERER));
    if(!avFrame||!avColor||t!=GL_FRAMEBUFFER_OES||eglGetCurrentSurface(EGL_DRAW)!=surf||glGetError()||
       c[0]<8||c[1]<8||c[2]<8||c[3]<8||(avDepth&&c[4]<16))stop("AVD incomplete drawable");
    return GL_FRAMEBUFFER_COMPLETE_OES;
}
static int reported;
static bool survey05,done05;static int still05;
extern "C" JNIEXPORT jboolean JNICALL Java_org_worldofgoo_recomp_Bench_complete(JNIEnv*,jclass){return __atomic_load_n(&done05,__ATOMIC_ACQUIRE);}
extern "C" JNIEXPORT jint JNICALL Java_org_worldofgoo_recomp_Bench_count(JNIEnv*,jclass){return __atomic_load_n(&reported,__ATOMIC_ACQUIRE);}
static void avRead(bool m,int id){
        char path[PATH_MAX];snprintf(path,sizeof path,"%s/view%d.rgba",docs,id);
        size_t bytes=backing08(canvasWidth)*768*4;
        auto *buf=malloc(bytes);if(!buf)stop("AVD allocation");
        glReadPixels(0,m?768:0,backing08(canvasWidth),768,GL_RGBA,GL_UNSIGNED_BYTE,buf);
        if(glGetError())stop("AVD capture");
        FILE *f=fopen(path,"wb");if(!f||fwrite(buf,1,bytes,f)!=bytes||fclose(f))stop("AVD recording");
        free(buf);
        LOG("AVD pixels f=%d draws=%d id=%d",presents,draws,id);
}
static bool reel07=false,quick07=false;
static void film07(bool m){
    // Only the independent diagnostic AVD. Exact pixels before any host video coding.
    if(!reel07||requestedFast||presents%2)return;
    int clip=presents>=510&&presents<750?1:presents>=1300&&presents<1900?2:presents>=2020&&presents<2200?3:presents>=3100&&presents<3520?4:0;
    if(!clip)return;
    static unsigned char frame[1664*768*4];
    char path[PATH_MAX];snprintf(path,sizeof path,"%s/video%d.bin",docs,clip);
    glReadPixels(0,m?768:0,backing08(canvasWidth),768,GL_RGBA,GL_UNSIGNED_BYTE,frame);
    if(glGetError())stop("LAB rgba");
    FILE*f=fopen(path,"ab");size_t bytes=backing08(canvasWidth)*768*4;
    if(!f||fwrite(frame,1,bytes,f)!=bytes||fclose(f))stop("LAB reel");
}
static void avShow(bool m){
    ++presents;film07(m);
    if(trace04&&!survey05&&(presents==1||presents==521||presents==566||presents%(requestedFast?360:180)==0))avRead(m,presents);
    else glFlush();
    __atomic_store_n(&reported,presents,__ATOMIC_RELEASE);
}
