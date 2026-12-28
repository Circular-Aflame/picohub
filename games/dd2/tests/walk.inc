auto one=[](Observation& o,int i,int sticks,Vec3 p,int grounded){
   Mat4 m=Identity();SetCol(m,3,p+Vec3{0,2,5.2f},1);
   bool cut=o.begin(true,sticks,1.+i/90.,true,p,grounded);o.apply(m);return cut;
 };
#include "rig.inc"
 {
   cfg.values.row[Camera]={.9f,-.35f,-3.6f,6.f};cfg.values.tilt=0;publish(cfg);
   Observation o;
   const Vec3 up{0,1,0};
   for(int i=0;i<=3;++i){
     const float a=.35f;const Vec3 b{sinf(a),0,cosf(a)};
     Mat4 head=Identity();SetCol(head,2,b,0);SetCol(head,0,Cross(up,b),0);
     SetCol(head,3,{.12f,0,-.2f},1);
     Vec3 root{0,0,i==2?-6.f:i==3?-6.5f:0.f};
     Mat4 m=Identity();SetCol(m,3,root+Vec3{.3f,2,5},1);
     o.begin(true,i==0?0:i==3?9:1,1.+i/90.,true,root,1,3.14159265f);
     o.apply(m,&head);
     if(i==2)assert(o.stepCut);
     if(i==3)assert(o.recallCut);
     Mat4 world=Mul(m,head);
     assert(Len(Col(world,2)-Vec3{0,0,1})<.0001f);
     assert(fabsf(Col(world,3).x)<.0001f && Col(world,3).z>root.z);
     assert(fabsf(Col(m,2).x)>.3f);
   }
   puts("PASS 6m auto and recall: tracked yaw and translation accounted once");
 }
 for(int step:{6,15,18,20,30}){
   cfg.values.row[Camera].size=step;publish(cfg);
   Observation o;int cuts=0;one(o,0,0,{},1);
   for(int i=0;i<=step*30;i++){
     if(one(o,i+1,1,{0,3.f*sinf(i*.1f),i*.1f},1)){
       cuts++;assert(i==cuts*step*10);
     }
   }
   assert(cuts==3);
 }
 puts("PASS 6,15,18,20,30 m intervals, walking toward camera and crossing +/-3 m elevation");
 for(int walking=0;walking<2;walking++){
   Observation o;one(o,0,0,{},1);
   Vec3 mark=Col(o.displayed,3);
   for(int i=1;i<=90;i++){
     assert(!one(o,i,walking && i<30?1:0,{walking*i*.03f,3.f*sinf(i*.0349066f),0},0));
     assert(Len(Col(o.displayed,3)-mark)<.00001f);
   }
   int cuts=0;
   for(int i=91;i<=180;i++)cuts+=one(o,i,0,{walking*2.7f,0,0},1);
   assert(cuts==0 && Len(Col(o.displayed,3)-mark)<1e-5f);
   assert(!one(o,181,1,{0,0,1},1));
   int stops=0;for(int i=182;i<=260;i++)stops+=one(o,i,0,{0,0,2},1);
   assert(stops==1);
 }
 puts("PASS stationary jump and in-air release: no landing cut or delayed movement; next walk works");
 Observation o;one(o,0,0,{},1);one(o,1,1,{},1);
 for(int i=2;i<=30;i++)assert(!one(o,i,1,{0,1,-31},0));
 int cuts=0;for(int i=31;i<=100;i++)cuts+=one(o,i,1,{0,0,-31},1);
 assert(cuts==0);
 puts("PASS crossing threshold midair does not cause a landing cut");
 for(int walking:{0,1}){
    Observation a;one(a,0,0,{},1);
    Vec3 before=Col(a.displayed,3);
    for(int i=1;i<150;i++){
        int keys=(i<24?4:0)|(walking && i<12?1:0);
        assert(!one(a,i,keys,{1.5f,.25f,1.8f},1));
        assert(Len(Col(a.displayed,3)-before)<1e-5f);
    }
    assert(!one(a,150,2,{},1));
    int turns=0;for(int i=151;i<200;i++)turns+=one(a,i,0,{},1);
    assert(turns==1 && !a.pinned);
 }
 puts("PASS shoulder guard covers transient movement, release, and deliberate right turn");
 Item close=Profile{}.row[Camera];close.z=-9;bound(close,Camera);assert(close.z==-4.45f);
 for(float arm:{2.8f,3.4f,4.2f,5.2f,6.2f}){
   Observation a;a.camera=close;a.hasRoot=true;
   Mat4 m=Identity();SetCol(m,3,{0,2,arm},1);a.limitPullback(m);
   assert(Col(m,3).z>=.7499f && Col(m,3).z<.81f);
 }
 MenuFlow f;assert(!f.update(true,true));assert(f.update(true,true));
 for(int i=0;i<7;i++)assert(f.update(true,false));
 assert(!f.update(true,false));assert(!statusHud("ui029999") && statusHud("ui020901"));
 puts("PASS close offset, minimum forward clearance, menu hysteresis, unknown selection layers");
}
