#pragma once
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <string>
#include <algorithm>
#include "vrmath.h"
#include "HudOcclusion.h"
namespace layout {
enum Id { Camera, Map, Skills, Orders, Other, Pawn, Enemy, Dialogue, Interact, TargetRing, Count };
inline const char* label(int id){
    static const char* names[]={"Camera","Minimap","Skills","Orders","HP / HUD","Pawn tags","Enemy HP","Dialogue","Interact","Target"};
    return names[id];
}
inline bool plate(int id){return id==Pawn||id==Enemy||id==TargetRing;}
// Unknown views include selection rectangles drawn separately from text.
// Only move confirmed gameplay groups out of the shared native canvas.
inline bool statusHud(const std::string& id){
    return id=="ui020901" || id=="ui021701" || id=="ui021902";
}
struct MenuFlow {
    bool flat=false;
    int ticks=0;
    bool update(bool enabled,bool paused){
        if(!enabled){flat=false;ticks=0;return false;}
        if(paused==flat)ticks=0;
        else if(++ticks>=(paused?2:8)){flat=paused;ticks=0;}
        return flat;
    }
};
inline float pivotX(int id){return id==Map?-.7375f:id==Skills?.602f:id==Orders?-.61f:0.f;}
inline float pivotY(int id){return id==Map?-.57037f:id==Skills?-.67f:id==Orders?-.885f:id==Other?-.86f:id==Dialogue?-.49f:0.f;}
inline volatile LONG capture=0;
struct Room {
    Vec3 origin{},eye{},look{};
    float yaw=0,hw=.61f;
    ULONGLONG time=0;
    LONG generation=0;
    bool valid=false;
};
inline Room room{};
inline SRWLOCK roomLock=SRWLOCK_INIT;
inline Room getRoom(){
    AcquireSRWLockShared(&roomLock);Room r=room;ReleaseSRWLockShared(&roomLock);return r;
}
inline void setRoom(Room r){
    AcquireSRWLockExclusive(&roomLock);room=r;ReleaseSRWLockExclusive(&roomLock);
}
struct Item { float x,y,z,size; };
// Use the same effective radius for the guide, gaze-centering, preview and
// live HUD. Keep the stored radius untouched until the user edits distance.
inline bool nearHud(int id){return id==Other || id==Interact || id==Dialogue;}
inline Item presented(int id,Item a){
    if(nearHud(id))a.z=std::min(a.z,hudDepth::DialogueLimit);
    return a;
}
struct Profile {
    // Camera: offsets in metres and maximum walking interval in metres.
    // Windows use azimuth and elevation (radians), radius (m), size.
    // Actor labels keep local offsets in metres.
    Item row[Count]={{.78868f,.25080f,-1.64996f,15.f},{-.49365f,.44290f,6.f,2.f},
        {-.51061f,.19475f,6.f,2.f},{-.25339f,.44956f,6.f,1.55144f},{-.50495f,.27569f,6.f,1.12118f},
        {0,.50895f,0,.68f},{.10718f,.51434f,0,.80f},{.09958f,-.01225f,3.2f,1.f},{0,-.25f,3.2f,1.05f},{0,0,0,1}};
    float tilt=0.f;
    bool centered=false;
    int clear=1;
    float cinema=0; // zero inherits the DD2VR screen setting
    float distance(float fallback)const{return cinema>0?cinema:fallback;}
};
// The old block was laid out in the left eye only. With Space Pro's
// asymmetric frusta a central head pose clipped the right-eye map and skill
// text. Keep all four angular offsets relative to one another. Do not steer
// with head pose, clamp individual eyes or migrate a customized block.
inline constexpr Item legacyDock[4]={{-.63565f,.49490f,6.f,2.f},
        {-.65261f,.24675f,6.f,2.f},{-.39539f,.50156f,6.f,1.55144f},{-.64695f,.32769f,6.f,1.12118f}};
inline bool dockMatches(const Profile& a,const Item* ref){
    for(int i=Map;i<=Other;++i){
        const auto& x=a.row[i];const auto& y=ref[i-Map];
        if(fabsf(x.x-y.x)>.000004f || fabsf(x.y-y.y)>.000004f ||
           fabsf(x.z-y.z)>.000004f || fabsf(x.size-y.size)>.000004f)return false;
    }
    return true;
}
inline void upgradeDock(Profile& a){
    if(!dockMatches(a,legacyDock))return;
    const Profile safe{};
    for(int i=Map;i<=Other;++i)a.row[i]=safe.row[i];
}
struct Surface { Vec3 center,right,up; };
struct Tag {Vec3 anchor{}; float u=0,v=0;};
struct Widget {
    float u,v,row;
    bool locate(const float* canvas,Vec3 p,bool prompt){
        if(!(canvas[0]>16 && canvas[1]>16 && p.x>1.f && p.x<canvas[0] && p.y>0 && p.y<canvas[1]))return false;
        const float y=(1.f-2.f*p.y/canvas[1])*canvas[0]/canvas[1];
        // A valid 16:9 control can occupy the entire source canvas.
        // 1.1 discarded the top and bottom 19% and moved it to the origin.
        if(!std::isfinite(y) || !(canvas[0]/canvas[1]<=3.f))return false;
        u=2.f*p.x/canvas[0]-1.f+(prompt?.14f:0.f);
        v=y;
        return true;
    }
    Vec3 origin(Vec3 center,Vec3 dx,Vec3 dy)const{return center-dx*u-dy*v;}
};
inline Surface surface(const Room& room,Item a){
    float t=a.x-room.yaw, c=cosf(t),s=sinf(t),u=sinf(a.y),v=cosf(a.y);
    return {room.origin+Vec3{s*v,u,-c*v}*a.z,{c,0,s},{-s*u,v,c*u}};
}
inline bool focus(Item& a,const Room& room){
    // Intersect centre-of-head ray with this window's sphere. Leaning
    // sideways must not introduce parallax when pressing RB.
    Vec3 p=room.eye-room.origin, f=Norm(room.look);
    float b=Dot(p,f), delta=b*b+a.z*a.z-Dot(p,p);
    if(!(delta>0 && Len(f)>.99f && sqrtf(delta)>b))return false;
    Vec3 q=p+f*(sqrtf(delta)-b);
    a.x=atan2f(q.x,-q.z)+room.yaw;
    a.y=atan2f(q.y,hypotf(q.x,q.z));
    return true;
}
inline void bound(Item& a,int id) {
    using std::clamp;
    if(id==Camera){
        a.x=clamp(a.x,-.90f,.90f); a.y=clamp(a.y,-.85f,.80f);
        a.z=clamp(a.z,-4.45f,2.4f); a.size=clamp(a.size,15.f,30.f);
    }else if(id==TargetRing){
        a.x=clamp(a.x,-.15f,.15f);a.y=clamp(a.y,-.15f,.15f);
        a.z=0; a.size=clamp(a.size,.55f,1.60f);
    }else if(plate(id)){
        a.x=clamp(a.x,-.7f,.7f);a.y=clamp(a.y,-.75f,1.2f);
        a.z=0; a.size=clamp(a.size,.4f,1.25f);
    }else{
        a.x=remainderf(a.x,6.283185307f); a.y=clamp(a.y,-1.54f,1.54f);
        a.z=clamp(a.z,1.6f,6.f); a.size=clamp(a.size,.5f,2.f);
    }
}
struct State {
    Profile values{}; int selected=-1; bool error=false;
    bool confirmExit=false; int holdPct=0;
};
inline SRWLOCK lock=SRWLOCK_INIT;
inline State live{};
inline volatile LONG screenMM=4000;
inline float screenDefault(){return InterlockedCompareExchange(&screenMM,0,0)*.001f;}
inline volatile LONG ready=0, blocked=-1, editing=0, serial=0;
inline volatile LONG titleSeen=0;
inline volatile LONG rightHandGuide=0;
inline bool open(){return InterlockedCompareExchange(&editing,0,0)!=0;}
constexpr int strip=380,tileSize=256;
static_assert(strip+tileSize*2<=900 && Count<=11 && tileSize*5<=1280);
enum class Hint { None, Welcome, Release, Saved, Cancel, TimedOut, Reset, Centered, Shoulder,
    Located, NoPose, Tilt, Near, Far, Limit, Waiting, Writing, Photo, PhotoFailed, Busy,
    ExitFailed, Closing, Picture, PadOff, PadSeen, PadInput };
inline bool padNote(Hint h){return h==Hint::PadOff || h==Hint::PadSeen || h==Hint::PadInput;}
struct Note { Hint kind=Hint::None; ULONGLONG until=0; };
inline SRWLOCK noteLock=SRWLOCK_INIT;
inline Note notice{};
inline void tell(Hint kind,ULONGLONG duration=2000){
    AcquireSRWLockExclusive(&noteLock);
    notice={kind,GetTickCount64()+duration};
    ReleaseSRWLockExclusive(&noteLock);
}
inline Note message(){
    AcquireSRWLockShared(&noteLock);auto n=notice;ReleaseSRWLockShared(&noteLock);
    if(GetTickCount64()>=n.until)n={};
    return n;
}
// One immutable copy on the XR host thread for rendering and placing both eyes.
struct GuideFrame { State state{}; Note note{}; bool menu=false; };
inline thread_local GuideFrame guide{};
// Switch sides only across a dead band, never in response to head jitter.
struct GuideDock {
    bool below=false;
    float offset(const State& state){
        int id=state.selected;
        if(id<=Camera || id>=Count)below=false;
        else {
            auto a=state.values.row[id];
            float angle=plate(id)?atan2f(.25f+a.y,4.f):a.y;
            if(angle>.13f)below=true;
            else if(angle<.04f)below=false;
        }
        return below?-.43f:.43f;
    }
};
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
    return (!n || n>=MAX_PATH)?L"":std::wstring(dir)+L"\\DD2VR-Layout-v4.txt";
}
inline Profile load(){
    Profile a{};
    const auto path=file();
    FILE* f=path.empty()?nullptr:_wfopen(path.c_str(),L"rb");
    int version=4;
    while(!f && !path.empty() && version>1){
        auto old=path;old[old.size()-5]=wchar_t('0'+--version);f=_wfopen(old.c_str(),L"rb");
    }
    if(!f) return a;
    bool ok=true;
    for(int i=0;i<(version==1?5:version<4?int(Interact):int(TargetRing));i++){
        auto& r=a.row[i];
        if(fscanf(f,"%f %f %f %f",&r.x,&r.y,&r.z,&r.size)!=4 ||
           !std::isfinite(r.x)||!std::isfinite(r.y)||!std::isfinite(r.z)||!std::isfinite(r.size)){ok=false;break;}
        if(version<3){
            // Older translations were authored for a different canvas. Preserve the established v1/v2 conversion here.
            auto base=i>=Map&&i<=Other?legacyDock[i-Map]:Profile{}.row[i];
            if(i==Camera)r.size=base.size;
            else if(!plate(i)){
                // Different coordinate system. Do not inherit off-screen
                // v1 canvas translations into the surrounding sphere.
                r.x=base.x;r.y=base.y;
            }
        }
        bound(r,i);
    }
    if(version==4){
        int center=0;
        if(fscanf(f,"%f %d",&a.tilt,&center)!=2 || !std::isfinite(a.tilt))ok=false;
        a.tilt=std::clamp(a.tilt,-12.f,15.f);
        a.centered=center==1;
        int clear=1;
        if(fscanf(f,"%d",&clear)==1 && clear>=0 && clear<=2)a.clear=clear;
        float dist=0;
        if(fscanf(f,"%f",&dist)==1 && std::isfinite(dist) && dist>=1 && dist<=10)a.cinema=dist;
        // Optional extension after the original v4 records. Old clients ignore it.
        Item ring{0,0,0,1};
        if(fscanf(f," ring %f %f %f",&ring.x,&ring.y,&ring.size)==3 &&
          std::isfinite(ring.x)&&std::isfinite(ring.y)&&std::isfinite(ring.size)){
            bound(ring,TargetRing);a.row[TargetRing]=ring;
        }
    }
    fclose(f);if(ok && version>=3)upgradeDock(a);return ok?a:Profile{};
}
inline bool save(const Profile& a){
    const auto path=file(),tmp=path+L".tmp";
    if(path.empty())return false;
    FILE *f=_wfopen(tmp.c_str(),L"wb");
    if(!f)return false;
    bool ok=true;
    // A camera-only save must not relocate the stable client's original dock.
    const Profile safe{};
    const bool factory=dockMatches(a,&safe.row[Map]);
    for(int i=0;i<TargetRing;i++){const auto r=factory&&i>=Map&&i<=Other?legacyDock[i-Map]:a.row[i]; if(fprintf(f,"%.5f %.5f %.5f %.5f\n",r.x,r.y,r.z,r.size)<0)ok=false;}
    if(fprintf(f,"%.2f %d\n%d\n%.3f\n",a.tilt,a.centered?1:0,a.clear,a.cinema)<0)ok=false;
    const auto ring=a.row[TargetRing];
    if(fprintf(f,"ring %.5f %.5f %.5f\n",ring.x,ring.y,ring.size)<0)ok=false;
    if(fclose(f)!=0)ok=false;
    return ok && MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
}
}
