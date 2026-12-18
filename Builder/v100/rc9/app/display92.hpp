#pragma once
// Display only. Guest canvas, callbacks and physics do not see the extra sky.
// Calibrations use the aspect of a submitted backdrop, never a profile or a level ID.
namespace display92 {
struct Fit {
    int width=0, top=0;
    int left(int w)const{return (w-width)/2;}
    double scale(int w)const{return double(width)/w;}
    void inverse(double &x,double &y,int w)const{
        if(width){x=(x-left(w))/scale(w);y=(y-top)/scale(w);}
    }
    unsigned encode()const{return unsigned(width)<<16|unsigned(top);}
    static Fit decode(unsigned v){return {int(v>>16),int(v&65535)};}
};
inline Fit compute(int w,int h,int family,int sourceHeight,float x0,float x1,float y0,float y1){
    if(w<=0||h<=0||x0>0||x1<w||y0>0||y1<h)return {};
    float shape=(y1-y0)/(x1-x0);
    // Width at historical density. Only validated, flat background compositions.
    bool narrow=family==1&&((sourceHeight==188&&__builtin_fabsf(shape-1.320171f)<0.0001f)
                          ||(sourceHeight==256&&__builtin_fabsf(shape-1.045536f)<0.0001f));
    bool tall=family==3&&__builtin_fabsf(shape-1.857012f)<0.0001f;
    int fit=narrow?h*43/30:tall?h*25/12:0;
    if(!fit||fit>=w)return {};
    double s=double(fit)/w;
    // Prefer bottom alignment. Never reveal beyond the top or bottom of the art.
    double missing=h*(1-s);
    double top=-y0*s<missing?-y0*s:missing;
    if(y1*s+top<h-.01)return {};
    return {fit,int(top+.5)};
}
static Fit frame;
static unsigned published;
static void publish(){__atomic_store_n(&published,frame.encode(),__ATOMIC_RELEASE);}
static Fit shown(){return Fit::decode(__atomic_load_n(&published,__ATOMIC_ACQUIRE));}
}
