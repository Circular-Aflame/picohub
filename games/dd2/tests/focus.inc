{
  ZoomStick z;
  assert(!z.sample(true,0,24000));
  assert(!z.sample(true,0,0));
  for(int dir:{-1,1}){
    for(int i=0;i<60;i++)assert(!z.sample(true,3700,dir*24000));
    assert(z.sample(true,0,0)==-dir && !z.sample(true,0,0));
  }
  assert(!z.sample(true,24000,24000) && !z.sample(true,100,26000) && !z.sample(true,0,0));
  z.sample(true,0,-24000);z.sample(false,0,0);assert(!z.sample(true,0,0));
  const float startZ=read().values.row[Camera].z;
  e.stepZoom(1);assert(fabsf(read().values.row[Camera].z-std::min(startZ+.45f,1.6f))<.0001f);
  assert(fabsf(load().row[Camera].z-startZ)<.0001f);
  toggle();tap(XINPUT_GAMEPAD_X);assert(read().values.row[Camera].size==15);
  tap(XINPUT_GAMEPAD_LEFT_THUMB);assert(read().values.centered);
  for(int i=0;i<20;i++)tap(XINPUT_GAMEPAD_RIGHT_SHOULDER);
  assert(read().values.tilt==15);
  for(int i=0;i<32;i++)tap(XINPUT_GAMEPAD_LEFT_SHOULDER);
  assert(read().values.tilt==-12);
  tap(XINPUT_GAMEPAD_A);assert(load().centered && load().tilt==-12);
  publish(cfg);
  puts("PASS zoom release, horizontal priority, disarm, memory only, centering, tilt limits and save");
  for(int angle=-12;angle<=15;angle++){
    Observation test;test.hasRoot=true;test.centered=true;test.tilt=angle;
    Mat4 m=Identity();SetCol(m,3,{.45f,2,5.2f},1);
    test.limitPullback(m);Vec3 pivot{0,1.4f,0},p=Col(m,3)-pivot;
    assert(fabsf(p.x)<1e-5f);
    test.orbit(m);Vec3 d=Col(m,3)-pivot;
    assert(fabsf(Len(d)-Len(p))<1e-5f && d.y>=-.55001f);
    assert(fabsf(Dot(d,Col(m,1))-p.y)<1e-5f && fabsf(Dot(d,Col(m,2))-p.z)<1e-5f);
    assert(fabsf(Dot(Col(m,1),Col(m,2)))<1e-5f);
  }
  puts("PASS 28 tilt settings, torso pivot, floor, radius, orthogonal basis");
  float canvas[]={1920,1080};
  for(bool prompt:{false,true})for(int eye:{-1,1}){
    Widget w{};assert(!w.locate(canvas,{0,236,0},prompt));
    float x=960+eye*167.f,y=540+eye*7.f;
    assert(w.locate(canvas,{x,y,0},prompt));
    auto arc=surface(Room{},Profile{}.row[prompt?Interact:Dialogue]);
    auto dx=arc.right*2.f,dy=arc.up*1.125f;
    auto pos=w.origin(arc.center,dx,dy)+dx*((x-960)/960+(prompt?.14f:0.f))+dy*((540-y)/303.75f);
    assert(Len(pos-arc.center)<.00001f);
  }
  puts("PASS synthetic per-eye dialogue and greeting offsets cancel in room coordinates");
}
