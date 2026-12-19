#pragma once
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <string>
#include <algorithm>
namespace layout {
enum Id { Camera, Map, Skills, Orders, Other, Pawn, Enemy, Dialogue, Count };
inline const char* label(int id){
    static const char* names[]={"Camera","Minimap","Skills","Orders","HP / HUD","Pawn tags","Enemy bars","Dialogue"};
    return names[id];
}
inline bool plate(int id){return id==Pawn||id==Enemy;}
inline float pivotX(int id){return id==Map?-.78f:id==Skills?.72f:id==Orders?-.70f:0.f;}
inline float pivotY(int id){return id==Map?-.64f:id==Skills?-.66f:id==Other?-.86f:id==Dialogue?-.49f:0.f;}
inline volatile LONG capture=0;
struct Room {float x,y,z,yaw,hw,h,ox,oy; bool valid;};
inline Room room{};
inline SRWLOCK roomLock=SRWLOCK_INIT;
inline Room getRoom(){
    AcquireSRWLockShared(&roomLock);Room r=room;ReleaseSRWLockShared(&roomLock);return r;
}
inline void setRoom(Room r){
    AcquireSRWLockExclusive(&roomLock);room=r;ReleaseSRWLockExclusive(&roomLock);
}
struct Item { float x,y,z,size; };
struct Profile {
    // Camera: offsets in metres and maximum walking interval in metres.
    // Panels: offset in canvas half-extents, depth in metres, scale.
    Item row[Count]={{.35f,-.18f,0,4.5f},{.10f,.09f,3.2f,1.f},
        {-.10f,.09f,3.2f,1.f},{.08f,-.04f,3.2f,1.f},{0,0,3.2f,1.f},
        {0,0,0,.68f},{0,0,0,.80f},{0,.20f,3.2f,1.f}};
};
inline void bound(Item& a,int id) {
    using std::clamp;
    if(id==Camera){
        a.x=clamp(a.x,-.90f,.90f); a.y=clamp(a.y,-.85f,.80f);
        a.z=clamp(a.z,-1.65f,.70f); a.size=clamp(a.size,2.5f,8.f);
    }else if(plate(id)){
        a.x=clamp(a.x,-.7f,.7f);a.y=clamp(a.y,-.75f,1.2f);
        a.z=0; a.size=clamp(a.size,.4f,1.25f);
    }else{
        a.x=clamp(a.x,-1.35f,1.35f); a.y=clamp(a.y,-1.35f,1.35f);
        a.z=clamp(a.z,1.6f,6.f); a.size=clamp(a.size,.55f,1.55f);
    }
}
struct State { Profile values{}; int selected=-1; bool error=false; };
inline SRWLOCK lock=SRWLOCK_INIT;
inline State live{};
inline volatile LONG ready=0, blocked=-1, editing=0, serial=0;
inline bool open(){return InterlockedCompareExchange(&editing,0,0)!=0;}
inline State read(){
    AcquireSRWLockShared(&lock); State s=live; ReleaseSRWLockShared(&lock);
    return s;
}
inline void publish(const State& s){
    AcquireSRWLockExclusive(&lock);live=s;ReleaseSRWLockExclusive(&lock);
    InterlockedExchange(&editing,s.selected>=0?1:0);
}
// Only the input thread uses disk. Share settings across profile swaps.
inline std::wstring file(){
    wchar_t dir[MAX_PATH];
    DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",dir,MAX_PATH);
    return (!n || n>=MAX_PATH)?L"":std::wstring(dir)+L"\\DD2VR-Layout-v2.txt";
}
inline Profile load(){
    Profile a{};
    const auto path=file();
    FILE* f=path.empty()?nullptr:_wfopen(path.c_str(),L"rb");
    bool legacy=false;
    if(!f && !path.empty()){
        auto old=path;old.replace(old.size()-5,1,L"1");f=_wfopen(old.c_str(),L"rb");legacy=true;
    }
    if(!f) return a;
    bool ok=true;
    for(int i=0;i<(legacy?5:Count);i++){
        auto& r=a.row[i];
        if(fscanf(f,"%f %f %f %f",&r.x,&r.y,&r.z,&r.size)!=4 ||
           !std::isfinite(r.x)||!std::isfinite(r.y)||!std::isfinite(r.z)||!std::isfinite(r.size)){ok=false;break;}
        bound(r,i);
    }
    fclose(f);return ok?a:Profile{};
}
inline bool save(const Profile& a){
    const auto path=file(),tmp=path+L".tmp";
    if(path.empty())return false;
    FILE *f=_wfopen(tmp.c_str(),L"wb");
    if(!f)return false;
    bool ok=true;
    for(auto r:a.row) if(fprintf(f,"%.5f %.5f %.5f %.5f\n",r.x,r.y,r.z,r.size)<0)ok=false;
    if(fclose(f)!=0)ok=false;
    return ok && MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
}
}
