#pragma once
#include <jni.h>
static uint64_t absoluteTime();
// Rendering only. The source texture always receives every original write.
// The alternate GL name is scoped to a draw. Nothing is written to guest memory.
namespace hd06 {
constexpr int Max=2048,Names=384;
constexpr size_t GPU=64ull<<20;
struct Key{
    int w,h,scale;
    unsigned char *source;
};
struct Page {
    GLuint guest,copy;
    int w,h,factor;
    size_t bytes;
    int whole;
};
struct Tile {GLuint guest;int x,y,dx,dy;bool shown;};
static Key pool[Max];
static Tile tiles[Max];
static Page pages[Names];
static int count;
static size_t budget,resident,high;
static GLuint bound;
static JNIEnv *thread;
static void clear(){
    for(int i=0;i<count;i++){free(pool[i].source);pool[i]={};}
    count=0;budget=0;
}
static bool append(JNIEnv*e,int w,int h,int factor,jbyteArray src){
    if(!src||count>=Max||(factor!=2&&factor!=4)||w<1||h<1||w>4096/factor||h>4096/factor)return false;
    int n=w*h*4,m=n*factor*factor;
    if(budget+m>(1792ull<<20)||m>(16<<20)||e->GetArrayLength(src)!=32)return false;
    auto a=(unsigned char*)malloc(32);
    if(!a)return false;
    e->GetByteArrayRegion(src,0,32,(jbyte*)a);
    if(e->ExceptionCheck()){free(a);return false;}
    for(int i=0;i<count;i++)if(pool[i].w==w&&pool[i].h==h&&!memcmp(a,pool[i].source,32)){
        free(a);return false;
    }
    pool[count++]={w,h,factor,a};budget+=m;
    return true;
}
// Name table only. A recycled hole cannot stop a lookup for an earlier spill.
// Remember the longest search needed by each bucket. This is monotonic, independent
// of deletion, and bounded to Names slots. Most lookups still visit one slot.
static unsigned short span09[Names];
static Page* page(GLuint id,bool create=false){
    if(!id||!count)return nullptr;
    const unsigned home=id%Names;
    unsigned firstFree=Names;
    for(unsigned k=0;k<(create?unsigned(Names):unsigned(span09[home]));k++){
        auto &p=pages[(home+k)%Names];
        if(p.guest==id)return &p;
        if(!p.guest&&firstFree==Names)firstFree=k;
        if(create&&firstFree<Names&&k+1>=span09[home])break;
    }
    if(!create)return nullptr;
    if(firstFree>=Names){
#ifdef LAB
        LOG("HD name table full id=%u",id);
#endif
        return nullptr;
    }
    if(firstFree+1>span09[home])span09[home]=(unsigned short)(firstFree+1);
#ifdef LAB
    if(firstFree>=8)LOG("HD name spill id=%u distance=%u",id,firstFree);
#endif
    return &pages[(home+firstFree)%Names];
}
static void drop(Page& p){
    if(p.copy){
        glDeleteTextures(1,&p.copy);
        resident-=p.bytes;
#ifdef LAB
        LOG("HD drop guest=%u bytes=%zu live=%zu",p.guest,p.bytes,resident);
#endif
        for(auto &t:tiles)if(t.guest==p.guest)t={};
        p.copy=0;p.whole=-1;p.bytes=0;p.factor=0;
    }
}
static void invalidate(GLuint name){if(auto p=page(name)){drop(*p);*p={};}}
static void allocate(GLenum target,int level,int w,int h,int format,int type,const void*data){
    if(!count||!bound)return;
    invalidate(bound);
    if(target==GL_TEXTURE_2D&&!level&&format==GL_RGBA&&type==GL_UNSIGNED_BYTE&&!data&&w>0&&h>0&&w<=4096&&h<=4096)
        if(auto p=page(bound,true))*p={bound,0,w,h,0,0,-1};
#ifdef LAB
    LOG("HD storage guest=%u wh=%dx%d init=%d",bound,w,h,int(data!=nullptr));
#endif
}
struct Payload {
    JNIEnv* e; jbyteArray b=nullptr;jbyte* data=nullptr;
    Payload(int i,int n):e(thread){
        if(!e||e->PushLocalFrame(4)<0){if(e)e->ExceptionClear();e=nullptr;return;}
        auto c=e->FindClass("org/worldofgoo/recomp/Play");
        auto f=c?e->GetStaticMethodID(c,"inflate","(II)Ljava/lang/Object;"):nullptr;
        auto value=f?e->CallStaticObjectMethod(c,f,i,n):nullptr;
        if(!e->ExceptionCheck()&&value){
            if(n>=(512<<10)){
                if(e->GetDirectBufferCapacity(value)==n)data=(jbyte*)e->GetDirectBufferAddress(value);
            }else{
                auto array=e->FindClass("[B");
                if(array&&e->IsInstanceOf(value,array)&&e->GetArrayLength((jbyteArray)value)==n){
                    b=(jbyteArray)value;data=e->GetByteArrayElements(b,nullptr);
                }
            }
        }
        if(e->ExceptionCheck())e->ExceptionClear();
    }
    ~Payload(){if(e){if(data&&b)e->ReleaseByteArrayElements(b,data,JNI_ABORT);e->PopLocalFrame(nullptr);}}
};
static bool compatible(GLint filter){return filter==GL_LINEAR||filter==GL_NEAREST;}
static pthread_t owner08;
static void afterRequest(const char*path,size_t bytes){
    if(!count||bytes<131072||!thread||!pthread_equal(owner08,pthread_self()))return;
    auto e=thread;
    if(!e->PushLocalFrame(4)){
        jclass c=e->FindClass("org/worldofgoo/recomp/Play");
        auto f=c?e->GetStaticMethodID(c,"requested","(Ljava/lang/String;I)V"):nullptr;
        if(f){auto name=e->NewStringUTF(path);if(name)e->CallStaticVoidMethod(c,f,name,int(bytes));}
        e->PopLocalFrame(nullptr);
    }
    if(e->ExceptionCheck())e->ExceptionClear();
}
static int identity08(int w,int h,const void *data){
    int i=-1;
    auto e=thread;
    if(!e||!pthread_equal(owner08,pthread_self()))return -1;
    if(!e->PushLocalFrame(4)){
        jclass c=e->FindClass("org/worldofgoo/recomp/Play");
        auto f=c?e->GetStaticMethodID(c,"identify","(IILjava/nio/ByteBuffer;)I"):nullptr;
        if(f){auto buffer=e->NewDirectByteBuffer(const_cast<void*>(data),4ull*w*h);if(buffer)i=e->CallStaticIntMethod(c,f,w,h,buffer);}
        e->PopLocalFrame(nullptr);
    }
    if(e->ExceptionCheck()){e->ExceptionClear();return -1;}
    return i;
}
// One auxiliary page per original atlas. Keep dyadic UVs and a 1-texel guard.
// Left/bottom first, constrained by the rectangles still alive. Never relocate a live tile.
constexpr int atlasWidth=512,atlasHeight=1024;
static bool place(GLuint guest,int w,int h,int& l,int& b){
    int best=atlasHeight+1;
    for(int i=-1;i<count;++i){
        if(i>=0&&tiles[i].guest!=guest)continue;
        int x=i<0?0:tiles[i].dx+pool[i].w*2+1;
        if(x+w>atlasWidth)continue;
        int y=0;
        for(int j=0;j<count;j++){
            auto&t=tiles[j];
            if(t.guest!=guest||x+w<=t.dx-1||x>=t.dx+pool[j].w*2+1)continue;
            int top=t.dy+pool[j].h*2+1;
            if(y<top)y=top;
        }
        if(y+h<=atlasHeight&&(y<best||(y==best&&x<l))){l=x;b=best=y;}
    }
    return best<=atlasHeight;
}
static void update(GLenum target,int level,int x,int y,int w,int h,int format,int type,const void*data){
    auto p=page(bound);
    if(!p)return;
    if(target!=GL_TEXTURE_2D||level||format!=GL_RGBA||type!=GL_UNSIGNED_BYTE||!data||x<0||y<0||w<1||h<1||w>p->w-x||h>p->h-y){invalidate(bound);return;}
    const bool whole=w==p->w&&h==p->h;
    if(whole||p->whole>=0)drop(*p);
    // Remove every certificate touched by a write, including partial overwrite.
    if(p->copy)for(int i=0;i<count;i++){
        auto&t=tiles[i];
        if(t.guest==bound&&t.x+pool[i].w>x&&x+w>t.x&&t.y+pool[i].h>y&&y+h>t.y)t={};
    }
    int match=-2;
    for(int i=0;i<count;i++){
        auto &s=pool[i];
        if(s.w!=w||s.h!=h)continue;
        if(match==-2)match=identity08(w,h,data);
        if(match!=i)continue;
        if(!whole&&(p->w!=1024||p->h!=1024||s.scale!=2||tiles[i].guest))return;
        if(p->copy&&p->factor!=s.scale)return;
        int a=s.scale,ww=whole?p->w*a:atlasWidth,hh=whole?p->h*a:atlasHeight;
        int l=0,b=0;
        if(!whole&&!place(bound,w*a+2,h*a+2,l,b)){
#ifdef LAB
            LOG("HD atlas full key=%d",i);
#endif
            return;
        }
        size_t size=4ull*ww*hh;
        if(!p->copy&&size>GPU-resident){
#ifdef LAB
            LOG("HD skip budget key=%d bytes=%zu live=%zu",i,size,resident);
#endif
            return;
        }
        GLint max=0,binding=0,params[4]={};
        GLenum keys[]={GL_TEXTURE_MIN_FILTER,GL_TEXTURE_MAG_FILTER,GL_TEXTURE_WRAP_S,GL_TEXTURE_WRAP_T};
        glGetIntegerv(GL_MAX_TEXTURE_SIZE,&max);glGetIntegerv(GL_TEXTURE_BINDING_2D,&binding);
        for(int j=0;j<4;j++)glGetTexParameteriv(target,keys[j],params+j);
        if(glGetError()!=GL_NO_ERROR||GLuint(binding)!=bound||ww>max||hh>max||!compatible(params[0]))return;
#ifdef LAB
        uint64_t start=absoluteTime();
#endif
        Payload pixels(i,w*h*a*a*4);
#ifdef LAB
        auto readEnd=absoluteTime();
#endif
        if(!pixels.data){
#ifdef LAB
            LOG("HD refuse key=%d payload",i);
#endif
            return;
        }
        GLuint copy=p->copy;
        if(!copy)glGenTextures(1,&copy);
        if(!copy){(void)glGetError();return;}
        glBindTexture(target,copy);
        if(glGetError()!=GL_NO_ERROR){if(!p->copy)glDeleteTextures(1,&copy);glBindTexture(target,bound);return;}
        if(!p->copy){
            for(int j=0;j<4;j++)glTexParameteri(target,keys[j],params[j]);
            glTexImage2D(target,0,GL_RGBA,ww,hh,0,GL_RGBA,GL_UNSIGNED_BYTE,whole?pixels.data:nullptr);
        }
        if(!whole){
            // Private shelf atlas with an explicit transparent one-texel gutter.
            // A single global scale is insufficient when cells come and go.
            static unsigned char blank[4*1024];
            glTexSubImage2D(target,0,l,b,1,h*a+2,format,type,blank);
            glTexSubImage2D(target,0,l+w*a+1,b,1,h*a+2,format,type,blank);
            glTexSubImage2D(target,0,l,b,w*a+2,1,format,type,blank);
            glTexSubImage2D(target,0,l,b+h*a+1,w*a+2,1,format,type,blank);
            glTexSubImage2D(target,0,l+1,b+1,w*a,h*a,format,type,pixels.data);
        }
        GLenum err=glGetError();glBindTexture(target,bound);
        if(err!=GL_NO_ERROR){
            if(p->copy)drop(*p);else glDeleteTextures(1,&copy);
            LOG("HD upload fallback %x",err);return;
        }
        if(!p->copy){resident+=size;high=resident>high?resident:high;}
        p->copy=copy;p->factor=a;p->bytes=size;
        if(whole){p->whole=i;tiles[i].shown=false;}
        else{
            tiles[i]={bound,x,y,l+1,b+1,false};
        }
#ifdef LAB
        LOG("COST08 key=%d t0=%llu t1=%llu t2=%llu",i,(unsigned long long)start,(unsigned long long)readEnd,(unsigned long long)absoluteTime());
        LOG("HD upload key=%d original=%u shadow=%u wh=%dx%d gpu=%dx%d rect=%d,%d factor=%d live=%zu peak=%zu us=%llu",i,bound,copy,w,h,ww,hh,x,y,a,resident,high,(unsigned long long)((absoluteTime()-start)/1000));
#endif
        return;
    }
}
static void parameter(GLenum t,GLenum k,GLint v){
    glTexParameteri(t,k,v);
    auto p=page(bound);
    if(!p||!p->copy||t!=GL_TEXTURE_2D)return;
    if(k==GL_TEXTURE_MIN_FILTER&&!compatible(v)){drop(*p);return;}
    glBindTexture(t,p->copy);glTexParameteri(t,k,v);glBindTexture(t,bound);
}
static int cell(const Page& p,const float*uv){
    // Exact dyadic UV bounds of all four corners, including mirrored quads.
    int lo=1025,hi=-1,bt=1025,tp=-1;
    for(int j=0;j<4;j++){
        float x=uv[7*j]*1024,y=uv[7*j+1]*1024;
        if(!(x>=0&&x<=1024&&y>=0&&y<=1024)||int(x)!=x||int(y)!=y)return -1;
        if(x<lo)lo=x;if(x>hi)hi=x;
        if(y<bt)bt=y;if(y>tp)tp=y;
    }
    if(hi==lo||bt==tp)return -1;
    unsigned corners=0;
    for(int j=0;j<4;j++){
        int x=int(uv[7*j]*1024),y=int(uv[7*j+1]*1024);
        if((x!=lo&&x!=hi)||(y!=bt&&y!=tp))return -1;
        corners|=1u<<((x==hi)+2*(y==tp));
    }
    if(corners!=15)return -1;
    for(int k=0;k<count;k++){
        auto&t=tiles[k];auto&s=pool[k];
        if(t.guest==p.guest&&lo==t.x&&bt==t.y&&hi==lo+s.w&&tp==bt+s.h)return k;
    }
    return -1;
}
static void observed(int key,Page& p){
#ifdef LAB
    if(!tiles[key].shown){LOG("HD draw key=%d original=%u shadow=%u",key,p.guest,p.copy);tiles[key].shown=true;}
#else
    (void)key;(void)p;
#endif
}
struct Draw {
    bool alternate=false,mixed=false;
    GLuint shadow=0;
    static constexpr int cap=1500;
    int cells[cap];
    // Only the private array is adjusted. The source remains available to the
    // interpolator and the next draw, with all original positions and UVs.
    template<class V> const V* remap(const V *src,int n){
        static V adjusted[cap*4];
        for(int i=0;i<n;i++){
            if(cells[i]<0){memcpy(adjusted+i*4,src+i*4,sizeof(V)*4);continue;}
            auto&t=tiles[cells[i]];
            for(int j=4*i;j<4*i+4;j++){
                adjusted[j]=src[j];
                adjusted[j].u=(src[j].u*2048.f+(t.dx-2*t.x))/atlasWidth;
                adjusted[j].v=src[j].v*2.f+(t.dy-2*t.y)/1024.f;
            }
        }
        return adjusted;
    }
    GLuint restore=0;
    Draw(GLuint id,bool enabled,const float*uv,int n){
        if(!enabled||id!=bound)return;
        auto p=page(id);
        if(!p||!p->copy)return;
        if(p->whole<0){
            if(!uv||n<1||n>cap)return;
            int hits=0;
            for(int j=0;j<n;j++)if((cells[j]=cell(*p,uv+28*j))>=0)++hits;
            if(!hits)return;
            mixed=hits!=n;
            if(mixed){
                // Original indices are byte offsets in the bound element buffer.
                GLint ib=0;glGetIntegerv(GL_ELEMENT_ARRAY_BUFFER_BINDING,&ib);
                if(!ib){mixed=false;return;}
                shadow=p->copy;
#ifdef LAB
                static unsigned examples;
                if(examples++<32)LOG("SPLIT09 id=%u hits=%d count=%d",id,hits,n);
#endif
            }
            alternate=true;
#ifdef LAB
            for(int j=0;j<n;j++)if(cells[j]>=0)observed(cells[j],*p);
#endif
        }else observed(p->whole,*p);
        glBindTexture(GL_TEXTURE_2D,p->copy);restore=id;
    }
    // The interleaved private array already holds the original UVs on misses.
    // Keep painter order. Do not split a strip, a non-quad or client indices.
    template<class F> void split(int n,F draw){
        for(int j=0;j<n;){
            bool hd=cells[j]>=0;int end=j+1;
            while(end<n&&((cells[end]>=0)==hd))++end;
            glBindTexture(GL_TEXTURE_2D,hd?shadow:restore);
            // Keep the original quad-index prefix. Rebase all interleaved
            // client pointers together, never rely on offset client indices.
            draw(4*j,(end-j)*6);
            j=end;
        }
        glBindTexture(GL_TEXTURE_2D,shadow);
    }
    ~Draw(){if(restore)glBindTexture(GL_TEXTURE_2D,restore);}
};
}
extern "C" JNIEXPORT jboolean JNICALL Java_org_worldofgoo_recomp_Play_hdAdd(JNIEnv*e,jclass,jint w,jint h,jint scale,jbyteArray src){
    return hd06::append(e,w,h,scale,src);
}
extern "C" JNIEXPORT void JNICALL Java_org_worldofgoo_recomp_Play_hdReset(JNIEnv*,jclass){hd06::clear();}

#include <android/imagedecoder.h>
extern "C" JNIEXPORT jbyteArray JNICALL Java_org_worldofgoo_recomp_Play_hdSource(JNIEnv*e,jclass,jstring name,jint w,jint h){
    if(!name||w<1||h<1||w>4096||h>4096||size_t(w)*h>8*1024*1024)return nullptr;
    const char* path=e->GetStringUTFChars(name,nullptr);
    if(!path)return nullptr;
    int fd=open(path,O_RDONLY|O_CLOEXEC|O_NOFOLLOW);
    e->ReleaseStringUTFChars(name,path);
    if(fd<0)return nullptr;
    AImageDecoder* decoder=nullptr;
    if(AImageDecoder_createFromFd(fd,&decoder)){close(fd);return nullptr;}
    auto hdr=AImageDecoder_getHeaderInfo(decoder);
    size_t n=size_t(w)*h*4;
    unsigned char* pixels=nullptr;jbyteArray out=nullptr;
    if(AImageDecoderHeaderInfo_getWidth(hdr)==w&&AImageDecoderHeaderInfo_getHeight(hdr)==h&&
       !AImageDecoder_setAndroidBitmapFormat(decoder,ANDROID_BITMAP_FORMAT_RGBA_8888)&&
       !AImageDecoder_setUnpremultipliedRequired(decoder,false)){
        pixels=(unsigned char*)malloc(n);
        if(pixels&&!AImageDecoder_decodeImage(decoder,pixels,w*4,n)){
            out=e->NewByteArray(n);
            if(out)e->SetByteArrayRegion(out,0,n,(jbyte*)pixels);
        }
    }
    free(pixels);AImageDecoder_delete(decoder);close(fd);return out;
}
