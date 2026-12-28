#include <windows.h>
#include <d3d12.h>
#include <algorithm>
#include <cmath>
#include "MinHook.h"
#include "log.h"
#include "vr.h"
#include "re.h"
#include "settings.h"
#include "compositor.h"
#include "StereoStreamline.h"
#include "CutRetry.h"
#include "PairGuard49.h"
#include "streamline/sl.h"
#include "streamline/sl_dlss.h"
#include "streamline/sl_matrix_helpers.h"

#include "Velocity51.h"
bool Velocity51Geometry(twin::Pass,float&);
bool GameSwapchainSize(unsigned*,unsigned*);
namespace stereo {
namespace {
constexpr uint32_t kRightViewport=0xDD21u;
constexpr unsigned kTagMask=15;
PFun_slEvaluateFeature* evaluate=nullptr;
PFun_slSetConstants* constants=nullptr;
PFun_slSetTag* tag=nullptr;
PFun_slSetTagForFrame* tagFrame=nullptr;
PFun_slDLSSSetOptions* options=nullptr;
PFun_slFreeResources* freeResources=nullptr;
volatile LONG failed=0;
bool ready=false;
SRWLOCK lock=SRWLOCK_INIT;

struct Guard {
    Guard(){AcquireSRWLockExclusive(&lock);}
    ~Guard(){ReleaseSRWLockExclusive(&lock);}
};
velocity51::Pool pool51;
struct PassState {
    velocity51::Input model{};
    sl::Extent region{};
    twin::Pass pass{};
    unsigned tags=0;
    bool constants=false,options=false,evaluated=false,blocked=false;
    void* exposure=nullptr;
};
PassState passes[32]{};
PairGuard49 guard49{};
bool forgetOnNext49=false;
PassState& Entry(twin::Pass pass){
    auto& item=passes[pass.seq%32];
    if(!item.pass.same(pass)){item={};item.pass=pass;}
    return item;
}
struct History {
    twin::Pass pass{};
    sl::float4x4 world{},proj{},previousWorld{},previousProj{};
    uint32_t width=0,height=0;
    bool continuous=false;
};
History history[2]{};
twin::Pass allowed{}; uint64_t allowedPair=0;
bool rightAllocated=false;
uint64_t lastRightEvaluation=0,lastCopySeq=0,lastCopyFence=0;

bool GeometryReady(){
    if(GraphicsChanging())return false;
    unsigned w=0,h=0,expectedW=0,expectedH=0;
    VrTargetSize(&expectedW,&expectedH);
    return GameSwapchainSize(&w,&h) && expectedW && w==expectedW && h==expectedH;
}
twin::Pass Current(){
    if(VrActiveMode()!=MODE_STEREO)return {};
    auto pass=VrTwinPass();
    if(!pass.valid())return {};
    {Guard guard;if(!allowed.same(pass))return {};}
    if(re::StereoOutputEye()!=pass.eye){
        Fault("engine render output does not match eye");
        return {};
    }
    return pass;
}
sl::ViewportHandle Mapped(const sl::ViewportHandle& viewport,twin::Pass pass){
    if(pass.valid() && uint32_t(viewport)!=0)Fault("unexpected game DLSS viewport");
    sl::ViewportHandle mapped(pass.valid() && pass.eye==1 && uint32_t(viewport)==0?kRightViewport:uint32_t(viewport));
    mapped.next=viewport.next;
    return mapped;
}
bool Finite(const sl::float4x4& m){
    for(int i=0;i<4;++i){
        auto r=m[i];if(!std::isfinite(r.x)||!std::isfinite(r.y)||!std::isfinite(r.z)||!std::isfinite(r.w))return false;
    }
    return true;
}
sl::float4x4 CameraToWorld(const sl::Constants& c){
    return {sl::float4(c.cameraRight.x,c.cameraRight.y,c.cameraRight.z,0.f),
        sl::float4(c.cameraUp.x,c.cameraUp.y,c.cameraUp.z,0.f),
        sl::float4(c.cameraFwd.x,c.cameraFwd.y,c.cameraFwd.z,0.f),
        sl::float4(c.cameraPos.x,c.cameraPos.y,c.cameraPos.z,1.f)};
}
bool FixConstants(sl::Constants& c,twin::Pass pass){
    const auto world=CameraToWorld(c);
    if(!Finite(world)||!Finite(c.cameraViewToClip)||!Finite(c.clipToCameraView))return false;
    Guard guard;
    auto& h=history[pass.eye];
    if(!h.pass.same(pass)){
        h.continuous=h.pass.valid() && h.pass.epoch==pass.epoch && h.pass.seq+2==pass.seq;
        h.previousWorld=h.continuous?h.world:world;
        h.previousProj=h.continuous?h.proj:c.cameraViewToClip;
        h.pass=pass;
    }
    h.world=world;h.proj=c.cameraViewToClip;
    if(!h.continuous)c.reset=sl::Boolean::eTrue;
    sl::float4x4 currToPrev{},clipToPrevView{};
    sl::calcCameraToPrevCamera(currToPrev,world,h.previousWorld);
    sl::matrixMul(clipToPrevView,c.clipToCameraView,currToPrev);
    sl::matrixMul(c.clipToPrevClip,clipToPrevView,h.previousProj);
    sl::matrixFullInvert(c.prevClipToClip,c.clipToPrevClip);
    return Finite(c.clipToPrevClip)&&Finite(c.prevClipToClip);
}
sl::Result SetConstants(const sl::Constants& values,const sl::FrameToken& frame,const sl::ViewportHandle& viewport){
    auto pass=Current();if(!pass.valid())return constants(values,frame,viewport);
    if(values.structVersion!=sl::kStructVersion2){Fault("unsupported constants version");return constants(values,frame,viewport);}
    sl::Constants copy=values;
    bool correct=FixConstants(copy,pass);
    if(!correct){Fault("nonfinite eye motion transforms");return constants(values,frame,viewport);}
    auto mapped=Mapped(viewport,pass);
    auto result=constants(copy,frame,mapped);
    float ipd=0;
    bool can=copy.depthInverted==sl::Boolean::eTrue && copy.cameraMotionIncluded==sl::Boolean::eTrue &&
        fabsf(copy.mvecScale.x-1)<.0001f && fabsf(copy.mvecScale.y-1)<.0001f &&
        copy.cameraViewToClip[3].z>.001f && fabsf(copy.cameraViewToClip[2].w+1)<.001f &&
        Velocity51Geometry(pass,ipd);
    {Guard guard;auto& item=Entry(pass);item.constants=result==sl::Result::eOk;
      item.model.p={};
      if(can)item.model.p={ipd*.5f*velocity51::W*copy.cameraViewToClip[0].x/copy.cameraViewToClip[3].z,
          -copy.cameraViewToClip[2].z,copy.jitterOffset.x,copy.jitterOffset.y,
          copy.cameraPos.x,copy.cameraPos.y,copy.cameraPos.z,copy.cameraFwd.x,copy.cameraFwd.y,copy.cameraFwd.z,
          copy.cameraRight.x,copy.cameraRight.y,copy.cameraRight.z,
          copy.cameraViewToClip[2].x,copy.cameraViewToClip[2].y,copy.cameraViewToClip[1].y};
    }
    if(result!=sl::Result::eOk)Fault("per-eye DLSS constants rejected");
    return result;
}
unsigned TagMask(const sl::ResourceTag* list,uint32_t count,void*& exposure){
    unsigned mask=0;
    if(!list || count>128)return mask;
    for(uint32_t i=0;i<count;++i){
        const auto& t=list[i];if(!t.resource || !t.resource->native)continue;
        if(t.type==sl::kBufferTypeDepth)mask|=1;
        if(t.type==sl::kBufferTypeMotionVectors)mask|=2;
        if(t.type==sl::kBufferTypeScalingInputColor)mask|=4;
        if(t.type==sl::kBufferTypeScalingOutputColor)mask|=8;
        if(t.type==sl::kBufferTypeExposure)exposure=t.resource->native;
    }
    return mask;
}
void RecordTags(twin::Pass pass,const sl::ResourceTag* list,uint32_t count,sl::Result result){
    if(result!=sl::Result::eOk){Fault("per-eye DLSS resource tagging rejected");return;}
    Guard guard;
    auto& entry=Entry(pass);
    entry.tags|=TagMask(list,count,entry.exposure);
    for(unsigned i=0;list && count<=128 && i<count;++i){
       const auto& t=list[i];auto r=t.resource;
       if(t.type!=sl::kBufferTypeMotionVectors && t.type!=sl::kBufferTypeDepth)continue;
       const auto& x=t.extent;
       const bool full=!x.left&&!x.top&&((!x.width&&!x.height)||
                       (x.width==velocity51::W&&x.height==velocity51::H));
       // A tag can revoke an earlier tag. Never retain an eOnlyValidNow
       // pointer beyond the tagging call, even when it looks like a scene MV.
       bool keep=r&&r->native&&full&&(t.lifecycle==sl::eValidUntilPresent||t.lifecycle==sl::eValidUntilEvaluate);
       if(!keep && r && r->native)LOG_ONCE("Audit52: native input retained, tag %u lifetime %d region %u %u %u %u",unsigned(t.type),int(t.lifecycle),x.left,x.top,x.width,x.height);
       auto native=keep?static_cast<ID3D12Resource*>(r->native):nullptr;
       if(t.type==sl::kBufferTypeMotionVectors){entry.model.mv=native;entry.model.ms=keep?r->state:0;entry.region=x;}
       if(t.type==sl::kBufferTypeDepth){entry.model.depth=native;entry.model.ds=keep?r->state:0;}
    }
}
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
sl::Result SetTag(const sl::ViewportHandle& viewport,const sl::ResourceTag* list,uint32_t count,sl::CommandBuffer* cmd){
    auto pass=Current();if(!pass.valid())return tag(viewport,list,count,cmd);
    auto mapped=Mapped(viewport,pass);
    auto result=tag(mapped,list,count,cmd);RecordTags(pass,list,count,result);return result;
}
#pragma GCC diagnostic pop
sl::Result SetTagFrame(const sl::FrameToken& frame,const sl::ViewportHandle& viewport,const sl::ResourceTag* list,uint32_t count,sl::CommandBuffer* cmd){
    auto pass=Current();if(!pass.valid())return tagFrame(frame,viewport,list,count,cmd);
    auto mapped=Mapped(viewport,pass);
    auto result=tagFrame(frame,mapped,list,count,cmd);RecordTags(pass,list,count,result);return result;
}
sl::Result SetOptions(const sl::ViewportHandle& viewport,const sl::DLSSOptions& values){
    auto pass=Current();if(!pass.valid())return options(viewport,values);
    if(values.structVersion!=sl::kStructVersion3 || values.mode==sl::DLSSMode::eOff){
        Fault("unsupported DLSS options");return options(viewport,values);
    }
    auto mapped=Mapped(viewport,pass);
    auto result=options(mapped,values);
    if(result==sl::Result::eOk){
        Guard guard;
        static int mode[2]={-1,-1};
        static uint32_t w[2]{},h[2]{};
        auto i=pass.eye;
        if(mode[i]!=int(values.mode)||w[i]!=values.outputWidth||h[i]!=values.outputHeight){
            mode[i]=int(values.mode);w[i]=values.outputWidth;h[i]=values.outputHeight;
            LOGI("Stereo41: DLSS eye %d preset %d output %ux%u",i,mode[i],w[i],h[i]);
        }
    }
    {Guard guard;Entry(pass).options=result==sl::Result::eOk;}
    if(result!=sl::Result::eOk)Fault("per-eye DLSS options rejected");
    return result;
}
sl::Result Evaluate(sl::Feature feature,const sl::FrameToken& frame,const sl::BaseStructure** inputs,uint32_t count,sl::CommandBuffer* cmd){
    auto pass=Current();
    if(!pass.valid()||feature!=sl::kFeatureDLSS)return evaluate(feature,frame,inputs,count,cmd);
    const sl::BaseStructure* mappedInputs[33]{};
    sl::ViewportHandle mapped(kRightViewport);
    unsigned found=0;bool originalView=false;
    if(inputs && count<=32){
        for(uint32_t i=0;i<count;++i){
            mappedInputs[i]=inputs[i];
            if(inputs[i] && inputs[i]->structType==sl::ViewportHandle::s_structType){
                ++found;const auto* v=static_cast<const sl::ViewportHandle*>(inputs[i]);
                originalView=uint32_t(*v)==0;
                if(pass.eye==1 && originalView){mapped.next=v->next;mappedInputs[i]=&mapped;}
            }
        }
    }
    bool valid=originalView && found==1;
    bool discard=false;
    {Guard guard;auto& entry=Entry(pass);
      static uint32_t epoch25=0;
      static unsigned pairs25=0;
      static uint64_t start25=0;
      if(epoch25!=pass.epoch){
          // Entry can have constants for both eyes but only a right DLSS evaluation.
          epoch25=pass.epoch;start25=pass.seq-pass.eye;pairs25=0;
      }
      valid=valid && entry.constants && entry.options && (entry.tags&kTagMask)==kTagMask;
      if(pass.eye==1){auto& left=passes[(pass.seq-1)%32];
        valid=valid && left.pass.valid() && left.pass.seq+1==pass.seq && left.pass.epoch==pass.epoch && left.pass.eye==0;
        static CutRetry retry;
        guard49.observe(pass.epoch,start25);
        if(entry.blocked &&
           originalView && found==1 && left.pass.valid() && left.pass.seq+1==pass.seq && left.pass.epoch==pass.epoch && left.pass.eye==0){
            // Another worker can report completion later for the same bad pass.
            // It is still ineligible for display.
            discard=true;
        }else if(!valid && guard49.retry(pass.seq,originalView && found==1,
                 left.pass.valid() && left.pass.eye==0 && left.pass.seq+1==pass.seq,left.pass.epoch==pass.epoch,entry.tags,
                 left.constants,left.evaluated,!!left.exposure,!!entry.exposure,entry.constants,entry.options)){
            discard=true;
            LOGW("Still49: delayed DLSS options at scene entry, reject both eyes of pass %llu",(unsigned long long)pass.seq);
        }else if(!valid && retry.hold(originalView && found==1,pass.eye,entry.tags,entry.constants,entry.options,
            left.pass.valid() && left.pass.eye==0 && left.pass.seq+1==pass.seq,left.pass.epoch==pass.epoch,
            left.evaluated,!!left.exposure,!!entry.exposure)){
            discard=true;left.evaluated=false;entry.evaluated=false;history[0]={};history[1]={};
            LOGW("Cut35: incomplete right pass, suppress pair %llu, reset both histories", (unsigned long long)pass.seq);
        }else if(valid && left.constants && (!left.exposure || !entry.exposure) && epoch25==pass.epoch &&
           pass.seq>start25 && pass.seq-start25<=5 && pairs25<3){
            ++pairs25;discard=true;
            // Do not fabricate a left evaluation. Never publish the incomplete pair.
            // The producer cannot publish a left slot by itself.
            LOGI("Pair25 left evaluated %d tags %u",int(left.evaluated),left.tags);
            left.evaluated=false;history[0]={};history[1]={};
            LOGW("Pair25 held epoch %u tick %llu missing exposure L=%d R=%d attempt %u",pass.epoch,(unsigned long long)left.pass.seq,!left.exposure,!entry.exposure,pairs25);
        }else{
            valid=valid && left.evaluated && left.exposure && entry.exposure==left.exposure;
            if(valid){
                retry.waiting=false;
                if(!guard49.synced && guard49.drops)LOGI("Still49: full pair recovered epoch %u tick %llu after %u drops",pass.epoch,(unsigned long long)pass.seq,guard49.drops);
                guard49.accepted();
            }
            if(valid && pairs25){
               LOGI("Pair25 exposure tags restored epoch %u tick %llu after %u held",pass.epoch,(unsigned long long)left.pass.seq,pairs25);
               pairs25=0;
            }
        }
        if(discard){
            guard49.block(pass.seq);
            left.blocked=entry.blocked=true;
            left.evaluated=entry.evaluated=false;
            history[0]={};history[1]={};forgetOnNext49=true;
        }
      }
    }
    if(!valid && !discard){
      {Guard guard;const auto& e=Entry(pass);const auto& l=passes[(pass.seq-1)%32];LOGW("Stereo21 reject pass %llu eye %d viewport present %d constants %d options %d tags %u exposure %p left pass %llu exposure %p",(unsigned long long)pass.seq,pass.eye,int(originalView && found==1),int(e.constants),int(e.options),e.tags,e.exposure,(unsigned long long)l.pass.seq,l.exposure);}
      Fault("DLSS pass missing matching options, constants, resource tags or common exposure");
    }
    // Only the right DLSS invocation gets a local tag. Do not mutate global
    // tags, write into the engine's velocity surface or rebind any pipeline.
    sl::Resource local51(sl::ResourceType::eTex2d,nullptr,uint32_t(velocity51::read));
    sl::ResourceTag tag51(&local51,sl::kBufferTypeMotionVectors,sl::eValidUntilEvaluate);
    if(valid && !discard && count<=32 && comp::g_copyFence && !GraphicsChanging()){
        Guard guard;auto& e=Entry(pass);
        auto changed=pool51.record((ID3D12GraphicsCommandList*)cmd,e.model,pass.seq,pass.eye,pass.epoch,
                                   comp::g_copyFence->GetCompletedValue());
        if(pass.eye==1){
            static unsigned applied=0,seen=0;
            applied+=changed?1:0;
            if(++seen==300){
                LOGI("Velocity51: %u/%u pairs used local animation vectors, last tile count %u",applied,seen,changed?pool51.plan.count:0u);
                applied=seen=0;
            }
        }
        if(changed){
            local51.native=changed;tag51.extent=e.region;
            mappedInputs[count++]=&tag51;
            LOG_ONCE("Velocity51: right DLSS local motion active, original surfaces preserved");
        }
    }
    auto result=evaluate(feature,frame,(pass.eye==1 && found==1 && originalView)?mappedInputs:inputs,count,cmd);
    {Guard guard;auto& done=Entry(pass);
      done.model={}; // tag lifetimes can end when evaluate returns
      done.evaluated=valid && !discard && !done.blocked && result==sl::Result::eOk;
      if(pass.eye==1 && found==1 && originalView){lastRightEvaluation=pass.seq;if(result==sl::Result::eOk)rightAllocated=true;}}
    if(result!=sl::Result::eOk)Fault("per-eye DLSS evaluation failed");
    static LONG evaluations[2]{};
    if(valid && !discard && result==sl::Result::eOk && InterlockedIncrement(&evaluations[pass.eye])%180==1)
        LOGI("Stereo21 accepted DLSS pass %llu eye %d viewport %u exposure resource identity only", (unsigned long long)pass.seq,pass.eye,pass.eye==1?kRightViewport:0u);
    return result;
}
sl::Result Free(sl::Feature feature,const sl::ViewportHandle& viewport){
    if(feature==sl::kFeatureDLSS && uint32_t(viewport)==0){
        bool live=false;{Guard guard;live=rightAllocated;}
        if(live && VrActiveMode()==MODE_STEREO)Fault("game rebuilt DLSS resources during stereo");
    }
    return freeResources(feature,viewport);
}
bool Hook(void* target,void* detour,void** original){
    return target && MH_CreateHook(target,detour,original)==MH_OK && MH_EnableHook(target)==MH_OK;
}
}
bool Faulted(){return InterlockedCompareExchange(&failed,0,0)!=0;}
void Fault(const char* reason){
    if(!InterlockedExchange(&failed,1))LOGW("Stereo21 declined: %s; stop publishing incomplete pairs and fall back to flat display",reason);
}
bool Prepare(){
    static bool attempted=false;
    if(attempted)return ready && !Faulted();
    attempted=true;
    HMODULE dll=GetModuleHandleW(L"sl.interposer.dll");
    if(!dll){Fault("Streamline module unavailable");return false;}
    auto proc=[&](const char* n){return (void*)GetProcAddress(dll,n);};
    auto getFeature=reinterpret_cast<PFun_slGetFeatureFunction*>(proc("slGetFeatureFunction"));
    void* setOptions=nullptr;
    if(!getFeature || getFeature(sl::kFeatureDLSS,"slDLSSSetOptions",setOptions)!=sl::Result::eOk){Fault("DLSS feature API unavailable");return false;}
    ready=Hook(proc("slEvaluateFeature"),(void*)Evaluate,(void**)&evaluate) &&
          Hook(proc("slSetConstants"),(void*)SetConstants,(void**)&constants) &&
          Hook(proc("slSetTag"),(void*)SetTag,(void**)&tag) &&
          Hook(proc("slSetTagForFrame"),(void*)SetTagFrame,(void**)&tagFrame) &&
          Hook(setOptions,(void*)SetOptions,(void**)&options) &&
          Hook(proc("slFreeResources"),(void*)Free,(void**)&freeResources);
    if(!ready)Fault("Streamline hook setup incomplete");
    else LOGI("Stereo21 Streamline ready: independent viewport %u for right eye",kRightViewport);
    return ready;
}
void BeginPass(){
    auto pass=VrTwinPass();
    bool geometry=pass.valid() && pass.eye==0 && ready && !Faulted() && GeometryReady();
    Guard guard;
    allowed={};
    if(!pass.valid()){allowedPair=0;return;}
    if(pass.eye==0){
        allowedPair=geometry?pass.seq:0;
        if(forgetOnNext49){history[0]={};history[1]={};forgetOnNext49=false;}
    }
    if(allowedPair && pass.seq==allowedPair+uint64_t(pass.eye)){
        allowed=pass;
        Entry(pass); // establish the pass before any worker publishes tags
    }
}
bool PassOK(uint64_t seq,uint32_t epoch,int eye){
    Guard guard;
    const auto& entry=passes[seq%32];
    return !Faulted() && entry.pass.valid() && entry.pass.seq==seq && entry.pass.epoch==epoch && entry.pass.eye==eye && entry.evaluated && !entry.blocked;
}
void NoteCopy(uint64_t seq,uint64_t fence){
    Guard guard;lastCopySeq=seq;lastCopyFence=fence;pool51.submitted(seq,fence);
}
void ReleaseInactive(){
    if(!ready || (g_set.vrMode==MODE_STEREO && !Faulted()) || !freeResources)return;
    bool release=false;
    {Guard guard;
      release=rightAllocated && lastRightEvaluation && lastCopySeq>=lastRightEvaluation && comp::g_copyFence &&
          comp::g_copyFence->GetCompletedValue()!=UINT64_MAX && comp::g_copyFence->GetCompletedValue()>=lastCopyFence;
      if(release){rightAllocated=false;history[0]={};history[1]={};}
    }
    if(release){
        auto result=freeResources(sl::kFeatureDLSS,sl::ViewportHandle(kRightViewport));
        LOGI("Stereo21 released right viewport after the game's completed copy fence: %u",(unsigned)result);
        if(result!=sl::Result::eOk){Guard guard;rightAllocated=true;}
    }
}
}
