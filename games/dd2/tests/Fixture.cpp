#include <cstdio>
#include <initializer_list>
#include <cmath>
#include <cstdarg>
#include <cstdlib>
#include "scan.h"
#include "UiTick48.h"
extern "C" void draw(float*);
void MenuTarget(unsigned,unsigned,bool);
void InstallMenuHighlight();
void MenuReport();
void LogWrite(char level,const char* fmt,...){
    va_list args; va_start(args,fmt); std::vprintf(fmt,args); va_end(args); puts("");
}
static int tests=0;
void check(unsigned w,unsigned h,bool change) {
    float f=9.f*w/(16.f*h);
    for(float y : {72.5f,148.5f,254.5f,355.0f}){
        float a[]={float(w),float(h),100.f,y*f,0,0};
        draw(a);
        if (std::abs(a[4]-(change?100.f:100.f*f))>.001f || std::abs(a[5]-(change?y:y*f))>.001f) {
            std::printf("FAIL %ux%u expected correction=%d got %.3f %.3f y=%.3f\n",w,h,int(change),a[4],a[5],y);
            std::exit(2);
        }
        ++tests;
    }
}
int main(){
    check(2592,2592,false);
    scan::Init(); InstallMenuHighlight();
    check(2592,2592,false);
    MenuTarget(2592,2592,true); check(2592,2592,true); check(1920,1080,false); check(1440,1080,false); MenuReport();
    MenuTarget(1440,1080,true); check(1440,1080,true); MenuReport();
    MenuTarget(1280,800,true); check(1280,800,true); MenuReport();
    MenuTarget(1920,1080,true); check(1920,1080,false);
    MenuTarget(3440,1440,true); check(3440,1440,false);
    MenuTarget(2592,2592,false); check(2592,2592,false);
    MenuTarget(0,0,true); check(2592,2592,false);
    // Dialogue lists and the separate cursor draw in either order.
    // Their X scaling is the same, but an answer row is already in native Y.
    for(auto w : {2592,3044,3264}){
        MenuTarget(w,2592,true);
        const float scale=9.f*w/(16.f*2592.f);
        for(bool talk:{true,false,true,false}) {
            ui48::publish(!talk,talk,false);
            for(float y : {565.f,645.f,725.f,805.f}){
                float a[]={float(w),2592.f,1275.f,talk?y:y*scale,0,0};
                draw(a);
                if(std::abs(a[4]-1275.f)>.001f || std::abs(a[5]-y)>.001f){
                    std::printf("FAIL %d dialogue=%d expected %.1f got %.2f %.2f\n",w,int(talk),y,a[4],a[5]);
                    return 2;
                }
                ++tests;
            }
        }
    }
    std::printf("PASS %d offline selections\n",tests);
}
