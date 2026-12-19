auto cfg=read();
 assert(cfg.values.row[Camera].size==15 && fabsf(cfg.values.row[Camera].x-.15f)<.0001f);
 assert(fabsf(load().row[Map].y-.49490f)<.0001f && load().row[Map].size>.91f);
 for(int angle=-180;angle<=180;angle+=5)for(int pitch=-70;pitch<=70;pitch+=5){
    float a=angle*.017453293f,p=pitch*.017453293f;
    Room r{};r.origin={1.1f,1.6f,-.7f};r.eye=r.origin+Vec3{.18f,.12f,-.1f};r.yaw=1.3f;
    r.look={sinf(a)*cosf(p),sinf(p),-cosf(a)*cosf(p)};
    Item m=load().row[Map];assert(focus(m,r));bound(m,Map);
    auto w=surface(r,m);Vec3 d=w.center-r.origin;
    assert(Len(Norm(w.center-r.eye)-r.look)<1e-5f);
    assert(Len(Cross(w.right,w.up)+Norm(d))<1e-5f);
    assert(fabsf(Len(d)-m.z)<1e-5f);
 }
 puts("PASS 2117 gaze rays, translated head, panel normals, v1 profile migration");
 toggle();right();
 Room r{};r.look={1,0,0};r.valid=true;r.generation=serial;r.time=GetTickCount64();setRoom(r);
 tap(XINPUT_GAMEPAD_RIGHT_SHOULDER);assert(fabsf(read().values.row[Map].x-1.570796f)<.0001f);
 tap(XINPUT_GAMEPAD_B);assert(read().values.row[Map].x<0);
 puts("PASS RB selected window only and B restores previous angle");
