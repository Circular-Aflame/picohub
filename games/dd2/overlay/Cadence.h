#pragma once
#include <windows.h>
namespace calm {
inline volatile LONG pace72=0;
// Follow 72 only while both the runtime period and observed wait cadence
// agree. Do not touch the physical refresh, projection, or saved refresh.
struct Cadence {
    ULONGLONG start=0,last=0;
    int ticks=0,consistent=0;
    bool slow=false;
    bool sample(ULONGLONG now,bool allow,double report){
        if(!allow || !(report>=71 && report<=73) || !last || now-last>150){
            start=last=now;ticks=consistent=0;return slow=false;
        }
        last=now;++ticks;
        if(now-start>=1000){
            double rate=1000.0*ticks/(now-start);
            consistent=rate>=70 && rate<=75?consistent+1:0;
            slow=consistent>=3;
            ticks=0;start=now;
        }
        return slow;
    }
};
}
