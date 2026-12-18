#pragma once
#include "blend04.hpp"
#include "strip05.hpp"
static bool makeMiddle;
static void depthStorage04(GLenum t,GLenum f,GLsizei w,GLsizei h){
    glRenderbufferStorageOES(t,f,backing08(w),h*(requestedFast?2:1));
}
static void viewport08(GLint x,GLint y,GLsizei w,GLsizei h){glViewport(x+wing08,y,w,h);}
static const Vertex04 *verts04;
static bool array04;
static GLuint tex04;
static const unsigned char* colors05;
static bool useTex05;
static void trackEnable05(GLenum t){if(t==GL_TEXTURE_2D)useTex05=true;glEnable(t);}
static void trackDisable05(GLenum t){if(t==GL_TEXTURE_2D)useTex05=false;glDisable(t);}
static void trackColor05(GLint n,GLenum t,GLsizei stride,const void*v){
    colors05=n==4&&t==GL_UNSIGNED_BYTE&&stride==28?(const unsigned char*)v:nullptr;
    glColorPointer(n,t,stride,v);
}
static void atlasWrite05(){
    if(makeMiddle)blend04::invalidate(tex04);
}
static void deleteTextures05(GLsizei n,const GLuint*ids){
    if(makeMiddle&&ids&&n>0){
        for(int i=0;i<n;++i)blend04::invalidate(ids[i]);
        strips05::reset();
    }
    if(hd06::count&&ids)for(int i=0;i<n;i++)hd06::invalidate(ids[i]);
    if(wing08&&ids)for(int i=0;i<n;i++)scenery08::store(ids[i],0,0);
    glDeleteTextures(n,ids);
}
static const float* uv07;
static void texCoord07(GLint n,GLenum t,GLsizei stride,const void* p){
    uv07=n==2&&t==GL_FLOAT&&stride==28?(const float*)p:nullptr;
    glTexCoordPointer(n,t,stride,p);
}
static void point07(const Vertex04* v){
    glVertexPointer(3,GL_FLOAT,28,v);
    glColorPointer(4,GL_UNSIGNED_BYTE,28,v[0].color);
    glTexCoordPointer(2,GL_FLOAT,28,&v[0].u);
}
// Resolve the draw at the platform boundary, after the selected
// ES1 adapter is defined. Both paths receive the correct array range.
static void split09(hd06::Draw &overlay,const Vertex04 *v,int n){
    overlay.split(n,[v](int vertex,int elements09){
        point07(v+vertex);
        glDrawElements(GL_TRIANGLES,elements09,GL_UNSIGNED_SHORT,nullptr);
    });
}
static int ordinal04;
static void pointArray(GLint n,GLenum t,GLsizei stride,const void *v){
    array04=n==3&&t==GL_FLOAT&&stride==28&&v;
    verts04=(const Vertex04*)v;
    glVertexPointer(n,t,stride,v);
}
static void bindAtlas(GLenum target,GLuint name){
    hd06::bound=name;
    tex04=name;
    glBindTexture(target,name);
}
#ifdef LAB
static void traceBatch(GLenum mode,GLsizei count){
    if(!array04||count<=0)return;
    if(presents%180!=179&&presents!=520&&presents!=565&&presents!=710&&presents!=1081&&presents!=1460&&presents!=2170)return;
    GLint sf,df,alpha,depth,blend,env,tex,vp[4];GLfloat m[16],p[16];
    glGetIntegerv(GL_BLEND_SRC,&sf);glGetIntegerv(GL_BLEND_DST,&df);
    glGetIntegerv(GL_ALPHA_TEST,&alpha);glGetIntegerv(GL_DEPTH_TEST,&depth);
    glGetIntegerv(GL_BLEND,&blend);glGetIntegerv(GL_TEXTURE_BINDING_2D,&tex);
    glGetTexEnviv(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,&env);
    glGetIntegerv(GL_VIEWPORT,vp);glGetFloatv(GL_MODELVIEW_MATRIX,m);glGetFloatv(GL_PROJECTION_MATRIX,p);
    LOG("BATCH f=%d n=%d tex=%d mode=%x count=%d blend=%d,%x,%x alpha=%d depth=%d env=%x viewport=%d,%d,%d,%d model=%.3f,%.3f,%.3f,%.3f proj=%.6f,%.6f,%.3f,%.3f textured=%d",
        presents,ordinal04,tex,mode,count,blend,sf,df,alpha,depth,env,vp[0],vp[1],vp[2],vp[3],m[0],m[5],m[12],m[13],p[0],p[5],p[12],p[13],int(useTex05));
    if(mode==GL_TRIANGLES && count%6==0)for(int j=0;j<count/6;++j){
        auto &a=verts04[4*j],&c=verts04[4*j+2];
        LOG("QUAD f=%d n=%d j=%d t=%d rgba=%u,%u,%u,%u xy=%.2f,%.2f,%.2f,%.2f uv=%.5f,%.5f,%.5f,%.5f uvb=%.5f,%.5f uvd=%.5f,%.5f",
            presents,ordinal04,j,tex,a.color[0],a.color[1],a.color[2],a.color[3],a.x,a.y,c.x,c.y,a.u,a.v,c.u,c.v,verts04[4*j+1].u,verts04[4*j+1].v,verts04[4*j+3].u,verts04[4*j+3].v);
    }
}
#endif
// Expand only certified scenery. Map its screen-space X into a wider GL viewport.
// Keep UVs, vertex colors, draw order and the actual client arrays unchanged.
static void wings08(const Vertex04* src,int n,int y){
    static Vertex04 tmp[4*1500];
    const int extension=scenery08::aperture;
    for(int i=0;i<4*n;i++){
        tmp[i]=src[i];tmp[i].x=(src[i].x+extension)*canvasWidth/(canvasWidth+2*extension);
    }
    glViewport(wing08-extension,y,canvasWidth+2*extension,768);
    point07(tmp);
}
static void submit04(GLenum mode,GLsizei count,GLenum type,const void *indices){
    ++ordinal04;
#ifdef LAB
    if(trace04)traceBatch(mode,count);
#endif
    bool packed=array04&&verts04&&uv07==&verts04[0].u&&colors05==verts04[0].color&&mode==GL_TRIANGLES&&count>0&&count<=9000&&count%6==0&&type==GL_UNSIGNED_SHORT&&!indices;
    hd06::Draw overlay(tex04,useTex05,packed?&verts04[0].u:nullptr,packed?count/6:0);
#ifdef AVD
    if(trace04&&packed&&callbacks%15==0){
        for(int j=0;j<count/6;++j){
            auto *v=verts04+j*4;
            int key=overlay.restore?(overlay.alternate?overlay.cells[j]:hd06::page(tex04)->whole):-1;
            LOG("Q8 %d %d %d %d %d %.1f %.1f %.1f %.1f %.5f %.5f %.5f %.5f",callbacks,ordinal04,j,tex04,key,v[0].x,v[0].y,v[2].x,v[2].y,v[0].u,v[0].v,v[2].u,v[2].v);
        }
    }
#endif
    if(wing08&&ordinal04==1)scenery08::aperture=0;
    bool decor=wing08&&packed&&useTex05&&!overlay.alternate&&scenery08::allow(tex04,verts04,count/6,ordinal04);
#ifdef AVD
    if(wing08&&ordinal04==1&&callbacks%30==0)LOG("EDGE08 f=%d sky=%d wing=%d",callbacks,scenery08::tags[tex04%512].kind,scenery08::aperture);
#endif
    if(decor)wings08(verts04,count/6,0);
    const auto *copy09=overlay.alternate?overlay.remap(verts04,count/6):nullptr;
    if(copy09)point07(copy09);
    if(overlay.mixed)split09(overlay,copy09,count/6);
    else elements(mode,count,type,indices);
    if(overlay.alternate)point07(verts04);
    if(decor){point07(verts04);viewport08(0,0,canvasWidth,768);}
    if(!makeMiddle)return;
    const bool strip=array04&&colors05&&!useTex05&&mode==GL_TRIANGLE_STRIP&&type==GL_UNSIGNED_SHORT&&!indices;
    const bool halfStrip=strip&&strips05::midpoint(verts04,colors05,count,ordinal04);
#ifdef LAB
    if(strip&&trace04)LOG("STRIP f=%d n=%d count=%d mid=%d",callbacks,ordinal04,count,int(halfStrip));
#endif
    const bool quads=array04&&colors05==verts04[0].color&&mode==GL_TRIANGLES&&count>0&&count%6==0&&
        count<=6*blend04::maxBatch&&type==GL_UNSIGNED_SHORT&&!indices;
    if(quads){
        blend04::batch(verts04,count/6,tex04);
#ifdef LAB
        if(trace04&&callbacks>=1370&&callbacks<1540&&ordinal04<=24){
            const Vertex04 *a=verts04,*b=blend04::middle;
            LOG("sample4 %d %d %d %d %u %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f",
                callbacks,presents+1,ordinal04,tex04,blend04::slot(a,tex04),
                a->x,a->y,a[2].x,a[2].y,b->x,b->y,b[2].x,b[2].y);
        }
#endif
    }
    if(quads||halfStrip){
        glVertexPointer(3,GL_FLOAT,28,blend04::middle);
        glColorPointer(4,GL_UNSIGNED_BYTE,28,blend04::middle[0].color);
    }
    if(decor)wings08(quads?blend04::middle:verts04,count/6,768);
    else viewport08(0,768,canvasWidth,768);
    if(overlay.alternate){copy09=overlay.remap(blend04::middle,count/6);point07(copy09);}
    if(overlay.mixed)split09(overlay,copy09,count/6);else glDrawElements(mode,count,type,indices);
    if(overlay.alternate)point07(verts04);
    if(decor)point07(verts04);
    viewport08(0,0,canvasWidth,768);
    if(quads||halfStrip){
        glVertexPointer(3,GL_FLOAT,28,verts04);
        glColorPointer(4,GL_UNSIGNED_BYTE,28,colors05);
    }
    if(glGetError()!=GL_NO_ERROR)stop("presentation geometry");
}
static void dropFramebuffers(GLsizei n,const GLuint* ids){
#ifdef LAB
    LOG("DELETE Framebuffers n=%d name=%u",n,n>0&&ids?*ids:~0u);
#endif
    if(n==1&&ids&&!*ids)return;
    glDeleteFramebuffersOES(n,ids);
}
static void dropRenderbuffers(GLsizei n,const GLuint* ids){
#ifdef LAB
    LOG("DELETE Renderbuffers n=%d name=%u",n,n>0&&ids?*ids:~0u);
#endif
    if(n==1&&ids&&!*ids)return;
    glDeleteRenderbuffersOES(n,ids);
}
