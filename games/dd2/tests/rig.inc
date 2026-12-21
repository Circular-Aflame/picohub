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
