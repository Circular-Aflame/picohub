 // Scripted native sway, zoom, and yaw must not affect a latched rig.
 {
   cfg.values.row[Camera].size=15;cfg.values.row[Camera].z=-3.55f;
   cfg.values.tilt=7;publish(cfg);
   Observation a;one(a,0,0,{},1);
   Mat4 initial=a.displayed;
   int intervals=0;
   for(int i=1;i<=500;i++){
     // A native camera which continually points toward the walking actor.
     Vec3 p{.125f*(i-1),.001f*i,0};
     float yaw=i*.012f;
     Mat4 m=Identity();
     SetCol(m,2,{sinf(yaw),0,cosf(yaw)},0);
     SetCol(m,0,{cosf(yaw),0,-sinf(yaw)},0);
     SetCol(m,3,p+Col(m,2)*(3.f+sinf(yaw))+Vec3{0,2.f+.5f*cosf(yaw),0},1);
     bool cut=a.begin(true,1,1.+i/90.,true,p,1);
     a.apply(m);
     if(cut){assert(a.stepCut);intervals++;}
     for(int k=0;k<3;k++)assert(Len(Col(m,k)-Col(initial,k))<1e-5f);
     Vec3 mark=Col(initial,3)+Vec3{intervals*15.f,intervals?.001f*(120*intervals+1):0,0};
     assert(Len(Col(m,3)-mark)<1e-4f);
   }
   assert(intervals==4);
   int stops=0;
   for(int i=501;i<600;i++)stops+=one(a,i,0,{63,1,0},1);
   assert(stops==1 && Len(Col(a.displayed,3)-Col(initial,3)-Vec3{63,1,0})<1e-4f);
   assert(!one(a,600,2,{63,1,0},1));
   int turns=0;
   for(int i=601;i<=660;i++){
     Mat4 m=Identity();SetCol(m,2,{1,0,0},0);SetCol(m,0,{0,0,-1},0);
     SetCol(m,3,{66,2,0},1);
     turns+=a.begin(true,i<610?2:0,1.+i/90.,true,{63,1,0},1);a.apply(m);
     if(i<610)assert(Len(Col(m,2)-Col(initial,2))<1e-5f);
   }
   assert(turns==1 && Col(a.displayed,2).x>.98f);
   Mat4 snapped=a.displayed;
   for(int i=661;i<780;i++)assert(!one(a,i,0,{63,1,0},1));
   for(int k=0;k<4;k++)assert(Len(Col(a.displayed,k)-Col(snapped,k))<1e-5f);
   puts("PASS locked pose, four exact interval offsets, release, snap and idle");
 }
 {
   cfg.values.row[Camera]={.5f,0.f,0.f,15.f};
   cfg.values.tilt=0.f;publish(cfg);
   Observation o;
   auto frame=[&](int i,int keys,Vec3 root,float yaw,bool recenter=false){
     Mat4 m=Identity();SetCol(m,3,root+Vec3{.6f,2.f,4.f},1);
     const bool cut=o.begin(true,keys,1.+i/90.,true,root,1,yaw,recenter);
     o.apply(m);return cut;
   };
   auto behind=[&](Vec3 root,Vec3 back){
     assert(Len(back-Col(o.displayed,2))<.0001f);
     Vec3 arm=Col(o.displayed,3)-root;arm.y=0;
     assert(Dot(arm,back)>1.f && Len(Cross(arm,back))<.0001f);
   };
   frame(0,0,{},0);behind({},{0,0,-1});
   assert(!frame(1,1,{},0));
   assert(!frame(2,1,{14.9f,0,0},1.5707963f));behind({},{0,0,-1});
   assert(frame(3,1,{15,0,0},1.5707963f));behind({15,0,0},{-1,0,0});
   assert(frame(4,9,{18,0,0},3.14159265f));behind({18,0,0},{0,0,1});
   assert(!frame(5,9,{18,0,0},0));behind({18,0,0},{0,0,1});
   assert(frame(6,1,{19,0,0},0,true));behind({19,0,0},{0,0,-1});
   for(int i=7;i<30;i++)frame(i,0,{20,0,0},-1.5707963f);
   behind({20,0,0},{1,0,0});
   for(float sign:{-1.f,1.f})for(float eye:{-.032f,.032f}){
     const Vec3 e{eye,0,0},p{.9f,.7f,5.f*sign};
     const Vec3 pulled=hudDepth::LockCenter(p,e,sign);
     assert((p.z-pulled.z)*sign>.1f);
     assert(Len(Cross(p-e,pulled-e))<.0001f);
   }
   puts("PASS recall and automatic follow rotate behind the actor; near-biased lock preserves each eye projection");
 }
