#pragma once
// Render-thread state. A timeout requests a fresh system frame. It never
// manufactures a frame timestamp or invokes the supplied program.
struct Pulse99 {
    unsigned long long serial=0,pending=0;
    long long requested=0;
    unsigned long long arm(long long now){
        if(++serial==0)++serial;
        pending=serial;requested=now;return pending;
    }
    bool accept(unsigned long long token){
        if(!pending||token!=pending)return false;
        pending=0;return true;
    }
    void cancel(){pending=0;}
    bool overdue(long long now)const{return pending&&now-requested>=100000000;}
};
