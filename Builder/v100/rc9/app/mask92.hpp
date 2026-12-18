#pragma once
// The guest submits flat strips with separate colour and position arrays.
// Match canvas geometry and flat shading, independently of shade, opacity or scene.
namespace matte92 {
// Solid decoded masks can be packed together, with source rectangles extending
// outside the canvas. Pixel identity is checked separately by the caller.
template<class Vertex> inline bool solidEdge(const Vertex* v,int w,int h){
    if(!v||w<=0||h<=0||v[0].x>0||v[1].x!=v[0].x||
       v[2].x<w||v[3].x!=v[2].x||v[0].y!=v[2].y||v[1].y!=v[3].y||
       v[0].y<v[1].y)return false;
    bool top=v[1].y<=0&&v[0].y>=0&&v[0].y<=h;
    bool bottom=v[0].y>=h&&v[1].y>=0&&v[1].y<=h;
    bool cover=v[1].y<=0&&v[0].y>=h;
    if(!top&&!bottom&&!cover)return false;
    for(int i=1;i<4;++i)if(v[i].z!=v[0].z||
       __builtin_memcmp(v[0].color,v[i].color,4))return false;
    return true;
}

template<class Vertex> inline bool edge(const Vertex* v,const unsigned char *rgba,int stride,int w,int h){
    if(!v||!rgba||w<=0||h<=0||stride<4)return false;
    if(v[0].x!=0||v[1].x!=0||v[2].x!=w||v[3].x!=w||
       v[0].y!=v[2].y||v[1].y!=v[3].y)return false;
    // The guest rounds its lower edge outward to h+1. Degenerate edges
    // still delimit the scene pass, although they cover no pixels.
    if(!(v[0].y>=v[1].y&&v[1].y>=0&&v[0].y<=h+1&&
        (v[1].y==0||v[0].y>=h)))return false;
    for(int i=1;i<4;++i){
        if(v[i].z!=v[0].z||__builtin_memcmp(rgba,rgba+i*stride,4))return false;
    }
    return true;
}
}
