#pragma once
// An exterior trim belongs to its layer. Tessellate away from the submitted
// edge at the source texel density. Never change a submitted vertex, height,
// depth, transform, sampler, input range, or the order of the next layer.
namespace coverage97 {
using V=Vertex04;
static V mesh[4*384];
static int extend(const V* v,int role,int w,int wing){
    if(role<=0||!wing||!v)return 0;
    const auto& first=material97::graphics[role-1];
    float width=v[2].x-v[0].x,height=v[0].y-v[1].y;
    if(!(width>0&&height>0&&width<32768&&height<32768)||
        v[0].x!=v[1].x||v[2].x!=v[3].x||v[0].y!=v[2].y||v[1].y!=v[3].y)return 0;
    for(int j=0;j<4;j++)if(v[j].u!=float(j>>1)||v[j].v!=float(1-(j&1))||
        v[j].z!=v[0].z||__builtin_memcmp(v[j].color,v[0].color,4))return 0;
    float aspect=width*first.h/(height*first.w);
    auto* img=&first;
    auto* end=material97::graphics+sizeof(material97::graphics)/sizeof(first);
    while(img<end&&img->name==first.name&&__builtin_fabsf(aspect-img->aspect)>.001f)++img;
    if(img==end||img->name!=first.name)return 0;
    int n=0;
    for(int side=0;side<2;++side){
        const auto& e=img->edge[side];if(!e.span)continue;
        const V* origin=v+2*side;
        float sign=side?1.f:-1.f,x=origin->x;
        float gap=side?w+wing-x:x+wing;
        // Scene XML positions are rounded. Test against the centre of the
        // first/last raster sample, not a mathematically exact boundary.
        if(!(gap>0&&gap<=wing+.5f))continue;
        // The source contour is sampled in twelve segments. Match its initial
        // tangent, then level it off. Keep the solid opposite edge pinned.
        int stride=1;
        float step=width*e.span/(12.f*img->w);
        if(step*192<gap){
            // A narrow source band can require more than 16 repeats.
            // Coarsen the tessellation, never the texel scale or period.
            stride=step*384>=gap?2:step*768>=gap?4:12;
            step*=stride;
        }
        if(step*192<gap)continue;
        V last[2]={origin[0],origin[1]};
        for(int j=1;j<=192;++j){
            int segment=j*stride;
            int p=segment%24;if(p>12)p=24-p;
            float d=j*step;
            float u=side-sign*(p*e.span)/(12.f*img->w);
            float fall=e.slope*e.span*segment/(segment+12.f)/img->h;
            V *q=mesh+4*n++;
            q[0]=last[0];q[1]=last[1];q[2]=origin[0];q[3]=origin[1];
            q[2].x=q[3].x=x+sign*d;
            q[2].u=q[3].u=u;
            float shift=fall+e.contour[p];
            if(shift>.42f)shift=.42f;
            if(shift<-.42f)shift=-.42f;
            q[3].y+=height*shift;
            last[0]=q[2];last[1]=q[3];
            if(!side){V a=q[0],b=q[1];q[0]=q[2];q[1]=q[3];q[2]=a;q[3]=b;}
            if(d>=gap)break;
        }
    }
    return n;
}
static void draw(const V*v,int role,int width,int wing){
    int n=extend(v,role,width,wing);
    if(!n)return;
    point07(mesh);
    glDrawElements(GL_TRIANGLES,n*6,GL_UNSIGNED_SHORT,nullptr);
    point07(v);
}
}
