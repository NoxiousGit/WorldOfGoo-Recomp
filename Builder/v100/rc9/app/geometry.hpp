#include "hud94.hpp"
#pragma once
#include "blend04.hpp"
#include "strip05.hpp"
#include "mask92.hpp"
#include "render95.hpp"
static bool makeMiddle;
// Union of the output spaces, including the full menu/HUD translations.
// Conservative CPU clipping only. GPU clipping uses each exact transaction.
extern "C" {
__attribute__((visibility("hidden"))) float render96_margin=0;
__attribute__((visibility("hidden"))) int render96_pixels=0;
}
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
    if(ids)for(int i=0;i<n;i++)scenery08::store(ids[i],0,0);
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
#include "coverage97.hpp"
// Resolve the draw at the platform boundary, after the selected
// ES1 adapter is defined. Both paths receive the correct array range.
static void split09(hd06::Draw &overlay,const Vertex04 *v,int n){
    overlay.split(n,[v](int vertex,int elements09){
        point07(v+vertex);
        glDrawElements(GL_TRIANGLES,elements09,GL_UNSIGNED_SHORT,nullptr);
    });
}
static int ordinal04;
static bool compositor95,film98;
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
static void submit04(GLenum mode,GLsizei count,GLenum type,const void *indices){
    ++ordinal04;
    if(ordinal04==1){compositor95=false;film98=false;render95::pass=render95::Space::Camera;}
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
#ifdef AVD
    if(array04&&colors05&&!useTex05&&mode==GL_TRIANGLE_STRIP&&count==4&&callbacks%5==0)
       LOG("EDGE92 f=%d n=%d xy=%.3f,%.3f %.3f,%.3f %.3f,%.3f %.3f,%.3f col=%u,%u,%u,%u",callbacks,ordinal04,verts04[0].x,verts04[0].y,verts04[1].x,verts04[1].y,verts04[2].x,verts04[2].y,verts04[3].x,verts04[3].y,colors05[0],colors05[1],colors05[2],colors05[3]);
#endif
    const int vh=int(view.rect.h*contentScale);
    const bool strip=array04&&colors05&&!useTex05&&mode==GL_TRIANGLE_STRIP&&type==GL_UNSIGNED_SHORT&&!indices;
    if(ordinal04==1){
        display92::frame={};hud94::draft={};hud94::following=false;hud94::vessel={};
    }
    auto &sprite=scenery08::tags[tex04%512];
    const int layer=packed&&useTex05&&sprite.id==tex04?sprite.kind:0;
    const bool burst=wing08&&layer==scenery08::Burst&&count==6&&!compositor95;
    if(burst){
        render95::pass=render95::Space::Map;
        // Retain the already qualified RC4 menu composition. It ends with
        // the scene's bottom matte, before movie/transition output begins.
        int centre=int((155.49f-20.f)*vh/600.f+.5f);
        hud94::draft.inputDx=hud94::draft.menuDx=centre<wing08?centre:wing08;
    }
    auto offset=hud94::observe(layer,verts04,packed&&useTex05?count/6:0,canvasWidth,vh,display92::frame);
    bool matte=strip&&count==4&&matte92::edge(verts04,colors05,sizeof(Vertex04),canvasWidth,vh);
    if(packed&&useTex05){
        bool masks=true;
        for(int k=0;masks&&k<count/6;k++)masks=
            material97::black(tex04,verts04+4*k)&&matte92::solidEdge(verts04+4*k,canvasWidth,vh);
        matte|=masks;
    }
    bool hud=wing08&&offset.r>offset.l;
    auto space=matte||layer==scenery08::CurvedBars?render95::Space::Screen:hud?render95::Space::Hud:render95::pass;
    if(packed&&useTex05&&compositor95){
        for(int k=0;k<count/6;k++)if(material97::movie(tex04,verts04+4*k)){film98=true;break;}
    }
    if(space==render95::Space::Cinematic&&!film98)space=render95::Space::Camera;
    if(film98&&!matte)space=render95::Space::Cinematic;
    bool backdrop=packed&&count==6&&(ordinal04==1||compositor95)&&
        (layer==1||layer==3||layer==scenery08::OpaqueBackdrop);
    if(compositor95&&backdrop&&verts04[0].color[3]&&
       verts04[0].x==verts04[1].x&&verts04[2].x==verts04[3].x&&
       verts04[0].y==verts04[2].y&&verts04[1].y==verts04[3].y&&
       verts04[0].x<=0&&verts04[2].x>=canvasWidth&&verts04[1].y<=0&&verts04[0].y>=vh)
        hud94::draft.inputDx=0; // The covering compositor uses screen coordinates.
    render95::Transaction transform(canvasWidth,vh,backing08(canvasWidth),wing08);
    transform.apply(space,verts04,backdrop,burst,offset.dx,offset.dy,hud94::draft.menuDx,0);
    // Delimit the next pass only AFTER choosing this draw's space. No texture
    // order or stale menu transform can leak into the original compositor.
    if(matte&&verts04[0].y>=vh){compositor95=true;render95::pass=render95::Space::Cinematic;}
    const auto *copy09=overlay.alternate?overlay.remap(verts04,count/6):nullptr;
    int role97=packed&&useTex05?material97::page(tex04):0;
    bool trim97=role97>0&&wing08&&count==6&&!overlay.alternate&&!backdrop&&
        space==render95::Space::Camera&&transform.viewport[0]==wing08&&
        transform.viewport[2]==canvasWidth&&transform.viewport[3]==vh;
    if(copy09)point07(copy09);
    if(overlay.mixed)split09(overlay,copy09,count/6);
    else elements(mode,count,type,indices);
    if(trim97)coverage97::draw(verts04,role97,canvasWidth,wing08);
    if(overlay.alternate)point07(verts04);
    if(!makeMiddle)return;
    const bool halfStrip=strip&&strips05::midpoint(verts04,colors05,count,ordinal04);
#ifdef LAB
    if(strip&&trace04)LOG("STRIP f=%d n=%d count=%d mid=%d",callbacks,ordinal04,count,int(halfStrip));
#endif
    const bool quads=array04&&colors05==verts04[0].color&&mode==GL_TRIANGLES&&count>0&&count%6==0&&
        count<=6*blend04::maxBatch&&type==GL_UNSIGNED_SHORT&&!indices;
    if(quads){
        bool particles[blend04::maxBatch];
        bool fx=packed&&useTex05&&(role97==0||role97==material97::Effect);
        if(fx)for(int k=0;k<count/6;k++){
            const auto *q=verts04+4*k;
            bool repeat=k&&q[0].u==q[-4].u&&q[0].v==q[-4].v&&q[3].u==q[-1].u&&q[3].v==q[-1].v;
            particles[k]=repeat?particles[k-1]:material97::effect(tex04,q);
        }
        bool assembly=packed&&useTex05;
        for(int k=0;assembly&&k<count/6;++k)assembly=material97::goo(tex04,verts04+4*k);
        blend04::batch(verts04,count/6,tex04,role97==material97::Font||assembly||matte,fx?particles:nullptr);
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
    // Re-evaluate backdrop coverage from the intermediate snapshot as well.
    // Both outputs consume geometry; neither can feed state back to the guest.
    transform.apply(space,quads||halfStrip?blend04::middle:verts04,backdrop,burst,
                    offset.dx,offset.dy,hud94::draft.menuDx,vh);
    if(overlay.alternate){copy09=overlay.remap(blend04::middle,count/6);point07(copy09);}
    if(overlay.mixed)split09(overlay,copy09,count/6);else glDrawElements(mode,count,type,indices);
    if(trim97)coverage97::draw(blend04::middle,role97,canvasWidth,wing08);
    if(overlay.alternate)point07(verts04);
    if(quads||halfStrip){
        glVertexPointer(3,GL_FLOAT,28,verts04);
        glColorPointer(4,GL_UNSIGNED_BYTE,28,colors05);
        if(trim97)glTexCoordPointer(2,GL_FLOAT,28,uv07);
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
