// A real EGL ES 1.x context for a headless probe. No simulated graphics responses.
#include <EGL/egl.h>
#include <GLES/gl.h>
static Obj layerClass,layer,glClass,context,viewClass,dictClass,dict,numberClass,boolean;
static Obj colorFormat,rgba8,retained;
static Obj *colorKey=&colorFormat,*rgbaValue=&rgba8,*backingKey=&retained;
static struct {
    P owner;
    Bounds rect;
    bool multiple,opaque,backing,configured;
    Obj *format;
} view;
static EGLDisplay egl;
static EGLSurface surf;
static EGLContext ctx;
static bool boolValue;
static P allocated(P cls,const char*){
    for(auto &c:classes)if(guest+c.slot==cls&&c.bytes>=8&&registry[&c-classes]){
        P p=obtain(c.bytes);at<P>(p,0)=cls;
        for(auto &o:owners)if(!o.p){o={p,1};return p;}
        stop("object table capacity");
    }
    stop("unknown class allocation");
}
static P identity(P o,const char*){return o;}
static P asClass(P cls,const char *name){
    for(auto &c:classes)if(guest+c.slot==cls&&eq(c.name,name))return cls;
    return nullptr;
}
struct Super {P self,cls;};
static P superFrame(Super *s,const char *sel,Bounds frame){
    if(eq(sel,"init")&&at<P>(s->self,0)==s->cls&&at<P>(s->cls,8)==(P)&baseClass)return s->self;
    if(!eq(sel,"initWithFrame:")||!asClass(s->cls,"IPhoneEAGLView")||at<P>(s->self,0)!=s->cls||
       at<P>(s->cls,8)!=(P)&viewClass||view.owner)stop("unqualified superclass method",sel);
    view.rect=frame;view.owner=s->self;
    printf("UIView frame=%.0f,%.0f %.0fx%.0f\n",frame.x,frame.y,frame.w,frame.h);
    auto send=(P(*)(P,const char*))sendMessage;
    layer.isa=send(s->cls,"layerClass");
    if(layer.isa!=(P)&layerClass)stop("CALayer subclass");
    return s->self;
}
static void enableTouch(P,const char*,bool b){view.multiple=b;}
static void opaque(P,const char*,bool b){view.opaque=b;}
static P layerOf(P,const char*){return (P)&layer;}
static P boxBool(P,const char*,bool b){boolValue=b;return (P)&boolean;}
extern "C" void appleDictionary();
extern "C" P makeDictionary(P,const char*,Obj *v,const uintptr_t *args){
    if(v!=&boolean||(Obj*)args[0]!=backingKey||(Obj*)args[1]!=rgbaValue||
       (Obj*)args[2]!=colorKey||args[3])stop("unqualified dictionary layout");
    dict.first=(P)v;dict.isa=(P)&dictClass;
    return (P)&dict;
}
static void drawable(P,const char*,P values){
    if(values!=(P)&dict||dict.first!=(P)&boolean||boolValue)stop("drawable options");
    view.backing=boolValue;view.format=rgbaValue;view.configured=true;
}
static P glAlloc(P,const char*){
    if(context.refs)stop("multiple contexts");
    context.isa=(P)&glClass;context.refs=1;
    return (P)&context;
}
static P glInit(P self,const char*,unsigned api){
    if(!view.configured||api!=1)stop("unsupported EAGL profile");
    egl=eglGetDisplay(EGL_DEFAULT_DISPLAY);
    EGLint major,minor,n;
    if(egl==EGL_NO_DISPLAY||!eglInitialize(egl,&major,&minor))stop("eglInitialize");
    EGLint attrs[]={EGL_RENDERABLE_TYPE,EGL_OPENGL_ES_BIT,EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,
        EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE};
    EGLConfig cfg;
    if(!eglChooseConfig(egl,attrs,&cfg,1,&n)||n!=1)stop("ES1 EGL config");
    EGLint dims[]={EGL_WIDTH,(int)view.rect.w,EGL_HEIGHT,(int)view.rect.h,EGL_NONE};
    surf=eglCreatePbufferSurface(egl,cfg,dims);
    EGLint options[]={EGL_CONTEXT_CLIENT_VERSION,1,EGL_NONE};
    ctx=eglCreateContext(egl,cfg,EGL_NO_CONTEXT,options);
    if(ctx==EGL_NO_CONTEXT||surf==EGL_NO_SURFACE)stop("EGL context or pbuffer");
    printf("EGL %d.%d pbuffer=%dx%d\n",major,minor,dims[1],dims[3]);
    return self;
}
static bool current(P,const char*,P target){
    if(target!=(P)&context||!ctx||!eglMakeCurrent(egl,surf,surf,ctx))stop("eglMakeCurrent");
    static thread_local bool logged;
    if(!logged)printf("GL %s renderer=%s\n",glGetString(GL_VERSION),glGetString(GL_RENDERER));
    logged=true;
    return eglGetCurrentContext()==ctx;
}
static void upload(GLenum target,GLsizeiptr n,const void *data,GLenum usage){
    glBufferData(target,n,data,usage);
    GLint observed=-1;glGetBufferParameteriv(target,GL_BUFFER_SIZE,&observed);
    if(observed!=n||glGetError()!=GL_NO_ERROR)stop("ES buffer transfer");
    printf("glBufferData verified target=%x bytes=%d\n",target,observed);
}
static P osVersion(P,const char*){return stringObject("8.0");}
static long numericCompare(P self,const char*,P other,unsigned long opt){
    if(opt!=64)stop("unsupported comparison");
    const char *a=value(self),*b=value(other);
    // Version numbers with decimal components separated by a dot.
    while(*a&&*b){
        if(*a<'0'||*a>'9'||*b<'0'||*b>'9')stop("nonnumeric version");
        char *ra,*rb;
        unsigned long x=strtoul(a,&ra,10),y=strtoul(b,&rb,10);
        if(x!=y)return x>y?1:-1;
        if(*ra!='.'||*rb!='.')return (*ra>*rb)-(*ra<*rb);
        a=ra+1;b=rb+1;
    }
    return (*a>*b)-(*a<*b);
}
