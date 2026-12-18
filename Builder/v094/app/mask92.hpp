#pragma once
// The guest submits flat strips with separate colour and position arrays.
// Match canvas geometry and flat shading, independently of shade, opacity or scene.
namespace matte92 {
template<class Vertex> inline bool edge(const Vertex* v,const unsigned char *rgba,int stride,int w,int h){
    if(!v||!rgba||w<=0||h<=0||stride<4)return false;
    if(v[0].x!=0||v[1].x!=0||v[2].x!=w||v[3].x!=w||
       v[0].y!=v[2].y||v[1].y!=v[3].y)return false;
    if(!(v[0].y>v[1].y&&v[1].y>=0&&v[0].y<=h&&
        (v[1].y==0||v[0].y==h)))return false;
    for(int i=1;i<4;++i){
        if(v[i].z!=v[0].z||__builtin_memcmp(rgba,rgba+i*stride,4))return false;
    }
    return true;
}
}
