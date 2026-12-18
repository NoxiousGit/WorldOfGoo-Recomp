// Pinned 105 only. The guest frees failed retries itself at +d6e9c.
// For completed UTF-8 conversions the result owns two other arrays. The scratch
// is read by +d6be8 until +d6ee4, then unreachable. Defer until AFTER the IMP.
static thread_local unsigned long reclaimed,returnedBytes;
static void dropScratch(P p){
    returnedBytes+=checked(p)->bytes;
    ++reclaimed;discard(p);
}
__attribute__((noinline)) static int boundedFormat(char *dest,size_t cap,const char *fmt,const uintptr_t *args){
    const auto caller=(uintptr_t)__builtin_return_address(0)-(uintptr_t)guest;
    int result=formatApple(dest,cap,fmt,args);
    if(caller==0xd6ecc&&pool.refs&&pending<8000&&result>0&&size_t(result)<cap){
        auto *header=checked((P)dest);
        if(header->site!=0xd6eac||header->bytes!=cap)stop("formatter ownership");
        if((byte)dest[0]!=0xff&&(byte)dest[0]!=0xfe&&dest[0]!=0)
            autorelease((P)dest,dropScratch);
    }
    return result;
}
