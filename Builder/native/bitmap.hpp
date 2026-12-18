// CoreGraphics subset limited to the exact bitmap and CTM exercised at +dd7a0.
#include <android/imagedecoder.h>
struct Image {P isa;int refs;size_t w,h;P rgba;};
struct Bitmap {P rgba;size_t w,h,stride;};
static unsigned char deviceRGB;
static unsigned spaces;
static void releaseImage(P);
static P loadImage(P,const char*,P path){
    const char *file=value(path);
    if(!present(file))stop("image absent from IPA",file);
    int fd=open(file,O_RDONLY|O_CLOEXEC|O_NOFOLLOW);
    if(fd<0)stop("unstaged UIImage",file);
    AImageDecoder *decoder=nullptr;
    if(AImageDecoder_createFromFd(fd,&decoder)!=ANDROID_IMAGE_DECODER_SUCCESS)stop("PNG header",file);
    auto hdr=AImageDecoder_getHeaderInfo(decoder);
    size_t w=AImageDecoderHeaderInfo_getWidth(hdr), h=AImageDecoderHeaderInfo_getHeight(hdr);
    if(!w||!h||w>4096||h>4096||w*h>8*1024*1024)stop("image dimensions");
    if(AImageDecoder_setAndroidBitmapFormat(decoder,ANDROID_BITMAP_FORMAT_RGBA_8888)||
       AImageDecoder_setUnpremultipliedRequired(decoder,false))stop("premultiplied RGBA");
    P rgba=obtain(4*w*h);
    if(AImageDecoder_decodeImage(decoder,rgba,w*4,w*h*4))stop("decode error",file);
    AImageDecoder_delete(decoder);close(fd);
    auto image=(Image*)obtain(sizeof(Image));
    *image={(P)&imageClass,1,w,h,rgba};
    printf("UIImage %s %zux%zu\n",file,w,h);return autorelease((P)image,releaseImage);
}
static Image *imageData(P p){
    auto *i=(Image*)p;
    if(!i||i->isa!=(P)&imageClass||i->refs<1)stop("CGImage handle");
    return i;
}
static P retainImage(P p){++imageData(p)->refs;return p;}
static void releaseImage(P p){auto *i=imageData(p);if(!--i->refs){discard(i->rgba);discard(p);}}
static size_t imageWidth(P p){return imageData(p)->w;}
static size_t imageHeight(P p){return imageData(p)->h;}
static P rgbSpace(){++spaces;return &deviceRGB;}
static void releaseSpace(P p){if(p!=&deviceRGB||!spaces)stop("CGColorSpace");--spaces;}
static Bitmap *bitmap(P pixels,size_t w,size_t h,size_t bits,size_t stride,P space,uint32_t info){
    if(!pixels||!w||!h||w>4096||h>4096||bits!=8||stride!=w*4||space!=&deviceRGB||!spaces||
       info!=0x4001||checked(pixels)->bytes<stride*h)stop("CGBitmapContext format");
    auto *b=(Bitmap*)obtain(sizeof(Bitmap));*b={pixels,w,h,stride};return b;
}
static void fullRect(Bitmap *b,Bounds r){
    if(r.x||r.y||r.w!=b->w||r.h!=b->h)stop("non-full bitmap rect");
}
static void clearBitmap(Bitmap *b,Bounds r){fullRect(b,r);memset(b->rgba,0,b->stride*b->h);}
static void translate(Bitmap*,double x,double y){if(x||y)stop("nonidentity CTM");}
static void drawBitmap(Bitmap *b,Bounds r,P source){
    fullRect(b,r);auto *i=imageData(source);
    if(i->w!=b->w||i->h!=b->h)stop("image scale");
    memcpy(b->rgba,i->rgba,b->stride*b->h);
}
static P getData(Bitmap *b){return b->rgba;}
static void releaseBitmap(P b){discard(b);}
static void textureUpdate(GLenum target,GLint level,GLint x,GLint y,GLsizei w,GLsizei h,GLenum f,GLenum t,const void *data){
    glTexSubImage2D(target,level,x,y,w,h,f,t,data);
    if(glGetError()!=GL_NO_ERROR)stop("image transfer");
    printf("glTexSubImage2D %dx%d at=%d,%d\n",w,h,x,y);
}
