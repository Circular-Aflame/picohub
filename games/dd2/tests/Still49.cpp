#include "TalkRig49.h"
#include "PairGuard49.h"
#include "Phase48.h"
#include "Twin.h"
#include "HudPolicy44.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
static int tests=0;
#define CHECK(x) do{++tests; if(!(x)){std::fprintf(stderr,"line %d: %s\n", __LINE__,#x);return 2;}}while(0)
int main(){
    using namespace ui48;
    using namespace layout;
    struct Element {const char* id; int route;};
    Element el[]={{"ui010201",Skills},{"ui020401",Orders},{"ui020301",Map},{"ui020901",Other},
    {"ui021701",Other},{"ui021902",Other},{"ui020501",hud44::Boss},{"ui022601",Pawn},{"ui020601",Enemy},
    {"ui020801",TargetRing},{"ui020802",TargetRing},{"ui020806",TargetRing},
    {"ui021301",Interact},{"ui020701",Interact},{"ui022901",Dialogue},{"ui021101",Dialogue},
    {"ui021601",hud44::Shared},{"ui01310301",hud44::Shared},{"ui011601",hud44::Shared}};
    for(bool talk:{false,true,true,false,true,false}){
        publish(false,talk,false);
        auto st=snapshot();
        for(auto it:el)CHECK(hud44::route(it.id,st.menu())==it.route);
    }
    publish(true,true,false);
    CHECK(!talking()&&snapshot().menu());
    CHECK(hud44::route("ui01310301",true)==hud44::Shared);
    CHECK(hud44::route("ui021601",true)==hud44::Shared);
    CHECK(!preview(true,Dialogue,Camera,Dialogue,Interact));
    CHECK(preview(true,Dialogue,Dialogue,Dialogue,Interact));
    CHECK(preview(false,Dialogue,Camera,Dialogue,Interact));
    CHECK(preview(true,Skills,Camera,Dialogue,Interact));
    Entrance entry;
    for(uint32_t i=0;i<200;i++)for(int call=0;call<3;call++)
        CHECK(entry.pending({i,Scene::Talk})==(i==0));
    CHECK(entry.pending({219,Scene::Talk}));
    CHECK(entry.pending({219,Scene::Talk}));
    CHECK(!entry.pending({220,Scene::Talk}));
    CHECK(entry.pending({221,Scene::World}));
    CHECK(entry.pending({0x3fffffffu,Scene::World}));
    CHECK(!entry.pending({0,Scene::World}));
    using Rig49=talk49::Rig;
    for(bool missing : {false,true})for(bool input : {false,true}){
        Observation ob;
        ob.active=ob.valid=ob.rigValid=ob.haveSample=true;
        ob.hasRoot=!missing;
        ob.sampleRoot=ob.root=ob.rigRoot={30,1,-55};
        if(missing)ob.root={};
        ob.camera=layout::read().values.row[Camera];
        ob.displayed=Identity();ob.rigArm={0,1.5f,4};ob.rigBack={0,0,1};
        SetCol(ob.displayed,3,{30,2.5f,-51},1);
        ob.held=ob.armed=ob.turnHeld=ob.airborne=input;
        Mat4 initial=ob.displayed;
        Vec3 actor=ob.sampleRoot;
        Rig49 rig;
        for(int i=0;i<520;i++){
            // A dialogue changes the game camera, but never our base, even
            // if the root is missing or the menu is entered temporarily.
            CHECK(rig.update(ob,true,false,false,false,i%5!=1,actor,1)==Rig49::Hold);
            CHECK(Len(Col(rig.saved.displayed,3)-Col(initial,3))==0.f);
            if(i==300){
                CHECK(rig.update(ob,false,false,true,false,false,{},0)==Rig49::Suspend);
                ob={};
            }
        }
        for(int i=0;i<6;i++)CHECK(rig.update(ob,false,true,false,false,false,{},0)==Rig49::Hold);
        CHECK(rig.update(ob,false,true,false,false,true,actor,8)==Rig49::Resume);
        CHECK(ob.valid && ob.rigValid && !ob.held && !ob.turnHeld && !ob.airborne);
        CHECK(!ob.begin(true,8,42,true,actor,1,1.f));
        Mat4 game=Identity();SetCol(game,3,{90,6,7},1);
        ob.apply(game);
        CHECK(Len(Col(game,3)-Col(initial,3))<.00001f);
        CHECK(rig.update(ob,false,true,false,false,true,actor,0)==Rig49::Play);
        CHECK(rig.update(ob,true,false,false,false,true,actor,0)==Rig49::Hold);
        Vec3 cell{128,0,-128};
        CHECK(rig.update(ob,true,false,false,false,true,actor+cell,0)==Rig49::Hold);
        CHECK(Len(Col(rig.saved.displayed,3)-Col(initial,3)-cell)<.00001f);
        CHECK(rig.update(ob,true,false,false,false,true,actor+Vec3{7,0,0},0)==Rig49::Abandon);
        CHECK(!rig.valid);
        CHECK(rig.update(ob,true,false,false,false,true,actor,0)==Rig49::Hold);
        CHECK(rig.update(ob,false,false,false,false,false,{},0)==Rig49::Abandon);
        CHECK(rig.update(ob,true,false,false,false,true,actor,0)==Rig49::Hold);
        CHECK(rig.update(ob,false,true,false,true,true,actor,0)==Rig49::Abandon);
        CHECK(rig.update(ob,true,false,false,false,true,actor,0)==Rig49::Hold);
        for(int i=0;i<6;i++)CHECK(rig.update(ob,false,true,false,false,false,{},0)==Rig49::Hold);
        CHECK(rig.update(ob,false,true,false,false,false,{},0)==Rig49::Abandon);
        CHECK(rig.update(ob,true,false,false,false,true,{NAN,0,1},0)==Rig49::Abandon);
        ob.rigValid=false;
        CHECK(rig.update(ob,true,false,false,false,false,actor,0)==Rig49::Play);
    }
    talk49::Intent req;
    CHECK(!req.sample(true,true,false,2));
    CHECK(!req.sample(true,true,true,2.2));
    CHECK(!req.sample(true,false,true,3));
    CHECK(req.sample(true,true,true,4));
    CHECK(req.sample(true,false,false,4.65));
    CHECK(!req.sample(true,true,false,4.67));
    CHECK(!req.sample(false,false,true,4.7));
    Observation walk;
    walk.active=walk.valid=walk.held=walk.armed=walk.hasRoot=walk.rigValid=true;
    auto config=layout::read().values;
    walk.centered=config.centered;walk.tilt=config.tilt;
    walk.camera=config.row[Camera];walk.lastPush=.5;
    CHECK(!walk.begin(true,0,1,true,{0,0,0},1,1.f,false,true));
    CHECK(walk.held && !walk.releaseCut);
    CHECK(walk.begin(true,0,2,true,{0,0,0},1,1.f,false,false));
    CHECK(walk.releaseCut);
    // Only the observed entry race is recoverable. Wrong-eye, late or
    // post-sync failures must not be disguised as a valid frame.
    PairGuard49 pg;
    pg.observe(20,2515);
    auto retry49=[&](uint64_t n,unsigned mask){
        return pg.retry(n,mask&1,mask&2,mask&4,(mask&8)?15:7,mask&16,!(mask&32),!(mask&64),mask&128,mask&256,!(mask&512));
    };
    for(unsigned k=0;k<1024;k++)CHECK(retry49(2516,k)==(k==1023));
    for(unsigned k=2510;k<2530;k++)CHECK(retry49(k,1023)==(k==2516||k==2518||k==2520));
    pg.block(2516);pg.block(2516);
    CHECK(pg.drops==1 && retry49(2518,1023));
    pg.block(2518);pg.block(2520);CHECK(!retry49(2520,1023));
    pg.observe(21,3000);CHECK(retry49(3001,1023));
    pg.accepted();CHECK(!retry49(3003,1023));
    pg.observe(21,3002);CHECK(!retry49(3003,1023));
    pg.observe(22,3010);CHECK(retry49(3011,1023));
    printf("PASS stationary conversation, pause, root loss, rebase, release input and stereo admission\n");
    // Repeat the observed dialogue in an unstable group: tick 1 -> 4,
    // then exit and a right-stick gesture. No menu draw or old-eye cursor.
    for(bool gap:{false,true})for(bool stereo:{false,true})
    for(bool gui:{false,true})for(bool shadow:{false,true})for(bool proj:{false,true}){
        ProcessPhase phase;
        CHECK(!phase.gameplay(gap,stereo,gui,shadow,proj));
        phase.enter();phase.enter();
        bool expected=gap && stereo && !gui && !shadow;
        CHECK(phase.gameplay(gap,stereo,gui,shadow,proj)==expected);
        phase.leave();
        CHECK(phase.gameplay(gap,stereo,gui,shadow,proj)==expected);
        phase.leave();
        CHECK(!phase.gameplay(gap,stereo,gui,shadow,proj));
        CHECK(phase.nativeViews==2*int(expected&&!proj));
        CHECK(phase.nativeProjs==2*int(expected&&proj));
    }
    float canvas[]={1920,1080};
    for(int row=1;row<1080;row++){
        for(bool prompt:{false,true}){
            Widget w{}; CHECK(w.locate(canvas,{401.f,float(row),0},prompt));
            Vec3 center={1,1,1},dx={.75f,0,0},dy={0,.42f,0};
            auto dest=w.origin(center,dx,dy)+dx*((401.f-960)/960+(prompt?.14f:0.f))+dy*((540-row)/303.75f);
            CHECK(Len(dest-center)<1.e-5f);
        }
    }
    Widget last={.11f,.8f,.2f},miss={};
    Mark m;
    CHECK(!m.sample({7,Scene::World},true,last));
    CHECK(m.sample({8,Scene::World},false,miss) && miss.u==last.u);
    CHECK(m.sample({9,Scene::World},false,miss));
    CHECK(!m.sample({10,Scene::World},false,miss));
    CHECK(!m.sample({11,Scene::World},true,last));
    CHECK(!m.sample({12,Scene::Talk},false,miss));
    CHECK(!m.sample({13,Scene::World},false,miss));
    twin::History history;
    uint32_t epoch=15;
    bool wasTalk=false;
    // Recorded conversation timeline in seconds.
    const double t[]={89.96,90.05,90.201,90.230,92.375,112.359,113.881,116.134,116.165,117.846};
    for(int j=0;j<10;j++){
        const bool talk=t[j]>=90.201 && t[j]<116.134;
        const bool boundary=wasTalk!=talk || j==9;
        if(boundary)++epoch;
        wasTalk=talk;
        for(int eye=0;eye<2;eye++){
            float now[16]={float(j*10+eye)},prev[16]{};
            twin::Pass pass{uint64_t(40+j*2+eye),epoch,eye};
            CHECK(history.resolve(pass,now,prev)==(j!=0&&!boundary));
            CHECK(prev[0]==float((j==0||boundary?j:j-1)*10+eye));
        }
    }
    CHECK(epoch==18);
    printf("PASS game/render boundary, full-height coordinates, missing roots and stereo history (%d total)\n",tests);
}
