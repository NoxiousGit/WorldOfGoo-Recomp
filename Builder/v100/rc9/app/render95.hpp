#pragma once
// Display-only spaces. Camera vertices keep their historical density; map and
// cinematic backdrops may cover the output independently of their foreground.
// Screen mattes keep their original vertical coverage, colour, timing and order.
namespace render95 {
enum class Space { Camera, Map, Cinematic, Screen, Hud };
static Space pass=Space::Camera;
inline float cover(int w,int h,int output,float l,float r,float t,float b,bool cinema=false){
    if(l>0||r<w||r<=l||b<=t)return 1.f;
    if(cinema?(t>h*.5f||b<h*.5f):(t>0||b<h))return 1.f;
    float factor=1.f;
    float side=output*.5f/(w*.5f-l);if(side>factor)factor=side;
    side=output*.5f/(r-w*.5f);if(side>factor)factor=side;
    return factor;
}
// One transaction for an endpoint AND its optional intermediate output. GL
// clip volume, viewport and projection always describe the same space. The
// caller's viewport and matrix mode are restored exactly, including partial
// viewports and the integer origin; no inferred "default" is left behind.
struct Transaction {
    GLint mode,viewport[4],clip[4];GLfloat projection[16],modelview[16],clear[4];GLboolean clipped;
    int w,h,output,wing;bool modelSaved=false,modelChanged=false;
    Transaction(int width,int height,int pixels,int margin):w(width),h(height),output(pixels),wing(margin){
#ifdef AVD
        mode=fx::mode?GL_PROJECTION:GL_MODELVIEW;
#else
        glGetIntegerv(GL_MATRIX_MODE,&mode);
#endif
        glGetIntegerv(GL_VIEWPORT,viewport);glGetFloatv(GL_PROJECTION_MATRIX,projection);
        glGetIntegerv(GL_SCISSOR_BOX,clip);clipped=glIsEnabled(GL_SCISSOR_TEST);glGetFloatv(GL_COLOR_CLEAR_VALUE,clear);
    }
    template<class V> void apply(Space space,const V* vertices,bool backdrop,bool disk,int dx,int dy,int menu,int row){
        GLfloat adjusted[16];__builtin_memcpy(adjusted,projection,sizeof adjusted);
        bool full=viewport[0]==wing&&viewport[2]==w&&viewport[3]==h;
        int x=viewport[0],y=viewport[1]+row,width=viewport[2];
        if(modelChanged){glMatrixMode(GL_MODELVIEW);glLoadMatrixf(modelview);glMatrixMode(mode);modelChanged=false;}
        if(wing&&full){
            x=0;width=output;
            float scale=space==Space::Screen?1.f:float(w)/output;
            float zoom=1.f;
            if(backdrop&&vertices&&vertices[0].x==vertices[1].x&&vertices[2].x==vertices[3].x&&
               vertices[0].y==vertices[2].y&&vertices[1].y==vertices[3].y)
                zoom=cover(w,h,output,vertices[0].x,vertices[2].x,vertices[1].y,vertices[0].y,space==Space::Cinematic);
            for(int j=0;j<16;j+=4){adjusted[j]=projection[j]*scale*zoom;adjusted[j+1]=projection[j+1]*zoom;}
            if(space==Space::Hud){x+=dx;y-=dy;}
            if(space==Space::Map&&menu){
                if(disk&&vertices){
                    auto q=vertices;
                    float cx=(q[0].x+q[3].x)*.5f,cy=(q[0].y+q[3].y)*.5f;
                    float ax=q[0].x-q[2].x,ay=q[0].y-q[2].y;
                    float side=__builtin_sqrtf(ax*ax+ay*ay);
                    // Retained RC4 disk coverage of the menu's original pan.
                    float pan=(1095.f*h/600.f-w)*.5f+20.f*h/600.f;
                    float ex=__builtin_fabsf(cx+menu-w*.5f);
                    float rx=output*.5f+(ex>pan?ex:pan);
                    float ry=h*.5f+__builtin_fabsf(cy-h*.5f);
                    float factor=side>0?2.f*__builtin_sqrtf(rx*rx+ry*ry)/side:1.f;
                    if(factor>1.f)for(int j=0;j<16;j+=4){
                        adjusted[j]=adjusted[j]*factor+(1.f-factor)*(2.f*cx-w)/output*projection[j+3];
                        adjusted[j+1]=adjusted[j+1]*factor+(1.f-factor)*(1.f-2.f*cy/h)*projection[j+3];
                    }
                }
                for(int j=0;j<16;j+=4)adjusted[j]+=2.f*menu/output*projection[j+3];
            }
        }
        if(wing&&full&&space==Space::Screen){
            // The supplied vertices describe an untextured or solid-colour
            // canvas mask. Its destination is the complete physical row.
            for(int i=0;i<16;i++)adjusted[i]=0;
            adjusted[0]=2.f/w;adjusted[5]=-2.f/h;adjusted[10]=-1;
            adjusted[12]=-1;adjusted[13]=adjusted[15]=1;
            if(!modelSaved){glGetFloatv(GL_MODELVIEW_MATRIX,modelview);modelSaved=true;}
            glMatrixMode(GL_MODELVIEW);glLoadIdentity();glMatrixMode(mode);modelChanged=true;
            glEnable(GL_SCISSOR_TEST);glScissor(0,y,output,viewport[3]);
        }
        glViewport(x,y,width,viewport[3]);
        glMatrixMode(GL_PROJECTION);glLoadMatrixf(adjusted);glMatrixMode(mode);
    }
    ~Transaction(){
        if(modelChanged){glMatrixMode(GL_MODELVIEW);glLoadMatrixf(modelview);}
        glMatrixMode(GL_PROJECTION);glLoadMatrixf(projection);glMatrixMode(mode);
        glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
        glScissor(clip[0],clip[1],clip[2],clip[3]);if(clipped)glEnable(GL_SCISSOR_TEST);else glDisable(GL_SCISSOR_TEST);
    }
};
}
