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
