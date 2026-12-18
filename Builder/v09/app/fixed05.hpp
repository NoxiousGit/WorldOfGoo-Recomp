#pragma once
#if !defined(AVD) || !defined(LAB)
#error Test adapter only
#endif
#include <GLES2/gl2.h>
namespace fx {
struct Mat{
    float v[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
};
static Mat stack[2][32];
static int top[2],mode;
static Mat& active(){return stack[mode][top[mode]];}
static void matrix(GLenum t){if(t!=GL_MODELVIEW&&t!=GL_PROJECTION)stop("matrix mode");mode=t==GL_PROJECTION;}
static void push(){if(top[mode]==31)stop("matrix overflow");auto a=active();++top[mode];active()=a;}
static void pop(){if(!top[mode])stop("matrix underflow");--top[mode];}
static void identity(){active()=Mat{};}
static void load(const float*m){memcpy(active().v,m,64);}
static void mult(const float*b){
    Mat a=active();float*r=active().v;
    for(int c=0;c<4;c++)for(int i=0;i<4;i++){
        float v=0;for(int k=0;k<4;k++)v+=a.v[4*k+i]*b[c*4+k];
        r[4*c+i]=v;
    }
}
static void translate(float x,float y,float z){Mat a;a.v[12]=x;a.v[13]=y;a.v[14]=z;mult(a.v);}
static void ortho(float l,float r,float b,float t,float n,float f){
    Mat a;a.v[0]=2/(r-l);a.v[5]=2/(t-b);a.v[10]=-2/(f-n);
    a.v[12]=-(l+r)/(r-l);a.v[13]=-(b+t)/(t-b);a.v[14]=-(f+n)/(f-n);
    mult(a.v);
}
static void get(GLenum k,float*out){
    if(k==GL_PROJECTION_MATRIX||k==GL_MODELVIEW_MATRIX){
        int i=k==GL_PROJECTION_MATRIX;memcpy(out,stack[i][top[i]].v,64);
    }else glGetFloatv(k,out);
}
static bool textured,testing;
static GLint compare=GL_ALWAYS;
static GLfloat ref;
static void alpha(GLenum c,float r){if(c<GL_NEVER||c>GL_ALWAYS)stop("alpha function");compare=c;ref=r;}
static void enable(GLenum k){if(k==GL_TEXTURE_2D)textured=true;else if(k==GL_ALPHA_TEST)testing=true;else glEnable(k);}
static void disable(GLenum k){if(k==GL_TEXTURE_2D)textured=false;else if(k==GL_ALPHA_TEST)testing=false;else if(k!=GL_LIGHTING)glDisable(k);}
static void env(GLenum t,GLenum k,float v){if(t!=GL_TEXTURE_ENV||k!=GL_TEXTURE_ENV_MODE||v!=GL_MODULATE)stop("modulate");}
static void states(GLenum k,GLint*p){if(k==GL_ALPHA_TEST)*p=testing;else if(k==GL_BLEND_SRC)glGetIntegerv(GL_BLEND_SRC_RGB,p);else if(k==GL_BLEND_DST)glGetIntegerv(GL_BLEND_DST_RGB,p);else glGetIntegerv(k,p);}
static void arrays(GLenum t){
    if(t!=GL_VERTEX_ARRAY&&t!=GL_COLOR_ARRAY&&t!=GL_TEXTURE_COORD_ARRAY)stop("array type");
    glEnableVertexAttribArray(t==GL_VERTEX_ARRAY?0:t==GL_COLOR_ARRAY?1:2);
}
static const void* ptr[3];
static void vertex(GLint n,GLenum t,GLsizei s,const void*p){if(n!=3||t!=GL_FLOAT||s!=28)stop("vertex");ptr[0]=p;}
static void color(GLint n,GLenum t,GLsizei s,const void*p){if(n!=4||t!=GL_UNSIGNED_BYTE||s!=28)stop("color");ptr[1]=p;}
static void uv(GLint n,GLenum t,GLsizei s,const void*p){if(n!=2||t!=GL_FLOAT||s!=28)stop("uv");ptr[2]=p;}
static GLuint program,vbo;
static GLint pm,mv,tex,ac,ar;
static void shader(GLenum type,const char*src){
    auto s=glCreateShader(type);glShaderSource(s,1,&src,nullptr);glCompileShader(s);
    GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
    if(!ok)stop("shader compile");
    glAttachShader(program,s);glDeleteShader(s);
}
static void setup(){
    program=glCreateProgram();
    shader(GL_VERTEX_SHADER,"attribute vec3 pos;attribute vec4 color;attribute vec2 uv;uniform mat4 proj,model;varying vec4 C;varying vec2 U;void main(){gl_Position=proj*model*vec4(pos,1.0);C=color;U=uv;}");
    shader(GL_FRAGMENT_SHADER,"precision highp float;uniform sampler2D atlas;uniform int useTex,cmp;uniform float ref;varying vec4 C;varying vec2 U;void main(){vec4 px=C;if(useTex==1)px*=texture2D(atlas,U);float a=px.a;if(cmp==0||(cmp==1&&a>=ref)||(cmp==2&&a!=ref)||(cmp==3&&a>ref)||(cmp==4&&a<=ref)||(cmp==5&&a==ref)||(cmp==6&&a<ref))discard;gl_FragColor=px;}");
    glBindAttribLocation(program,0,"pos");glBindAttribLocation(program,1,"color");glBindAttribLocation(program,2,"uv");
    glLinkProgram(program);GLint ok;glGetProgramiv(program,GL_LINK_STATUS,&ok);if(!ok)stop("link");
    glUseProgram(program);glGenBuffers(1,&vbo);
    pm=glGetUniformLocation(program,"proj");mv=glGetUniformLocation(program,"model");tex=glGetUniformLocation(program,"useTex");ac=glGetUniformLocation(program,"cmp");ar=glGetUniformLocation(program,"ref");
}
static void draw(GLenum t,GLsizei n,GLenum type,const void*i){
    if(!program)setup();
    bool strip=t==GL_TRIANGLE_STRIP&&!textured;
    if((!strip&&(t!=GL_TRIANGLES||n%6))||type!=GL_UNSIGNED_SHORT||i||!ptr[0]||!ptr[1]||(textured&&!ptr[2]))stop("AVD draw contract");
    if(!strip&&(P)ptr[1]!=(P)ptr[0]+12)stop("AVD color stride");
    glUniformMatrix4fv(pm,1,GL_FALSE,stack[1][top[1]].v);
    glUniformMatrix4fv(mv,1,GL_FALSE,stack[0][top[0]].v);
    glUniform1i(tex,textured);glUniform1i(ac,testing?compare-GL_NEVER:7);glUniform1f(ar,ref);
    glBindBuffer(GL_ARRAY_BUFFER,vbo);
    int bytes=strip?n*28:(n/6)*4*28;
    if(strip){
        static unsigned char block[6000*28];
        if(n<0||n>6000)stop("strip count");
        for(int j=0;j<n;j++){memcpy(block+28*j,(P)ptr[0]+28*j,12);memcpy(block+28*j+12,(P)ptr[1]+28*j,4);}
        glBufferData(GL_ARRAY_BUFFER,bytes,block,GL_STREAM_DRAW);
    }else glBufferData(GL_ARRAY_BUFFER,bytes,ptr[0],GL_STREAM_DRAW);
    if(textured&&(P)ptr[2]!=(P)ptr[0]+16){
        // Midpoint path leaves UVs on the original array.
        for(int k=0;k<(n/6)*4;++k)if(memcmp((P)ptr[2]+28*k,(P)ptr[0]+16+28*k,8))stop("AVD midpoint UV");
    }
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,28,nullptr);
    glVertexAttribPointer(1,4,GL_UNSIGNED_BYTE,GL_TRUE,28,(void*)12);
    glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,28,(void*)16);
    glDrawElements(t,n,type,i);glBindBuffer(GL_ARRAY_BUFFER,0);
}
}
#define glAlphaFunc fx::alpha
#define glMatrixMode fx::matrix
#define glPushMatrix fx::push
#define glPopMatrix fx::pop
#define glLoadIdentity fx::identity
#define glLoadMatrixf fx::load
#define glMultMatrixf fx::mult
#define glTranslatef fx::translate
#define glOrthof fx::ortho
#define glGetFloatv fx::get
#define glEnable fx::enable
#define glDisable fx::disable
#define glTexEnvf fx::env
#define glEnableClientState fx::arrays
#define glVertexPointer fx::vertex
#define glColorPointer fx::color
#define glTexCoordPointer fx::uv
#define glDrawElements fx::draw
#define glGetTexEnviv(t,k,p) (*(p)=GL_MODULATE)
#define glGetIntegerv fx::states

