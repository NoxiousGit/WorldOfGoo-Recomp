// Bounded QuickTime IMA4 decoder for the pinned input profile.
// A packet stores 64 samples per channel with the low nibble first.
#pragma once
namespace ima4 {
using U=unsigned char;
static unsigned be(const U *d){return unsigned(d[0])<<24|unsigned(d[1])<<16|unsigned(d[2])<<8|d[3];}
static unsigned inspect(const U *d,unsigned size,unsigned *channels){
    if(size<4096||size>32*1024*1024||be(d)!=0x464f524d||be(d+4)!=size-8||
       be(d+8)!=0x41494643||be(d+12)!=0x46564552||be(d+16)!=4||be(d+20)!=0xa2805140||
       be(d+24)!=0x434f4d4d||be(d+28)!=30||d[32]||d[33]<1||d[33]>2||
       be(d+40)!=0x400eac44||be(d+44)||d[48]||d[49]||be(d+50)!=0x696d6134||
       be(d+62)!=0x464c4c52||be(d+66)!=4010||be(d+4080)!=0x53534e44||
       be(d+4084)!=size-4088||be(d+4088)||be(d+4092))return 0;
    unsigned packets=be(d+34),ch=d[33];
    if(!packets||packets>32*1024*1024/(128*ch)||size-4096!=packets*34*ch)return 0;
    *channels=ch;
    return packets*64;
}
static void decode(const U *d,unsigned channels,unsigned frames,short *out){
    static constexpr int adjust[8]={-1,-1,-1,-1,2,4,6,8};
    static constexpr int step[89]={
        7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,
        60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,
        371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,
        1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,
        6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,
        20350,22385,24623,27086,29794,32767};
    int pred[2]={},idx[2]={};
    d+=4096;
    for(unsigned n=0;n<frames;n+=64)for(unsigned c=0;c<channels;++c,d+=34){
        int p=short((d[0]<<8)|(d[1]&128)),j=d[1]&127;
        if(j==idx[c]&&pred[c]-p<=127&&p-pred[c]<=127)p=pred[c];
        if(j>88)j=88;
        for(int i=0;i<64;i++){
            int code=(d[2+i/2]>>(4*(i&1)))&15,scale=step[j];
            int delta=(scale>>3)+((code&1)?scale>>2:0)+((code&2)?scale>>1:0)+((code&4)?scale:0);
            p+=(code&8)?-delta:delta;
            p=p>32767?32767:(p< -32768?-32768:p);
            j+=adjust[code&7];j=j>88?88:(j<0?0:j);
            out[(n+i)*channels+c]=short(p);
        }
        pred[c]=p;idx[c]=j;
    }
}
}
