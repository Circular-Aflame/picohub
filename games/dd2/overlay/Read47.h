// TDB 83. Use the native text metrics and native panels, at the same depth
// as the corresponding text. No persistence in the user's UI or save.
struct ScopedPanel47 {
    void *panel{},*getP{},*setP{},*getS{},*setS{};
    V4 p{},s{};
    bool place(void* object,float dx,float dy,float sx=1.f,float sy=1.f){
        if(!object || !std::isfinite(dx+dy+sx+sy) || sx<=0 || sy<=0)return false;
        getP=tdb::FindMethodOf(object,"get_Position");setP=tdb::FindMethodOf(object,"set_Position");
        if(!getP || !setP)return false;
        tdb::CallOut(getP,&p,object);
        if(!std::isfinite(p.x+p.y) || fabsf(p.x)>8192 || fabsf(p.y)>8192)return false;
        if(sx!=1 || sy!=1){
            getS=tdb::FindMethodOf(object,"get_Scale");setS=tdb::FindMethodOf(object,"set_Scale");
            if(!getS || !setS)return false;
            tdb::CallOut(getS,&s,object);
            if(!(s.x>.001f && s.x<8 && s.y>.001f && s.y<8))return false;
            V4 t=s;t.x*=sx;t.y*=sy;tdb::Call<void*>(setS,object,&t);
        }
        V4 q=p;q.x+=dx;q.y+=dy;
        tdb::Call<void*>(setP,object,&q);
        panel=object;
        return true;
    }
    void reset(){
        if(panel){tdb::Call<void*>(setP,panel,&p);if(setS)tdb::Call<void*>(setS,panel,&s);panel=nullptr;}
    }
};

static void ScopeDialogue47(void* ui,void* bg,ScopedPanel47& r){
    if(!bg || !M.arrLength || !M.arrValue || !scan::Readable(ui,328))return;
    auto list=Rd<uintptr_t>((uintptr_t)ui+320);
    if(!list || !scan::Readable((void*)list,28))return;
    auto ar=Reference((void*)list,16,"System.Array");
    const int count=Rd<int>(list+24);
    static auto measure=tdb::FindMethod("via.gui.Text","get_DisplaySize",true);
    if(!ar || !measure || count<1 || count>16 || tdb::Call<int>(M.arrLength,ar,0)<count)return;
    float l=1920.f,t=1080.f,b=0.f,h=0.f;
    for(int i=0;i<count;i++){
        auto item=tdb::Call<void*>(M.arrValue,ar,i);
        if(!item || !tdb::IsA(item,"app.ui021101.TalkInfo"))continue;
        auto text=Reference(item,32,"via.gui.Text");
        Vec3 pos{};V4 size{};
        if(!text || !UiPoint(text,pos))continue;
        tdb::CallOut(measure,&size,text);
        if(!(size.x>=1.f && size.x<=1900 && size.y>=8 && size.y<=600 &&
             pos.x>=0 && pos.x<=1920 && pos.y>=0 && pos.y<=1150))continue;
        l=std::min(l,pos.x-.5f*size.x);
        h=std::max(h,pos.x+.5f*size.x);
        t=std::min(t,pos.y-size.y+21.f);
        b=std::max(b,pos.y+21.f);
    }
    if(h<=l || b<=t)return;
    // Native BG includes a top-to-bottom fade. Bound it to the measured
    // block plus side bearings and clear the first answer's hit area.
    float width=std::min(h-l+54.f,1920.f),height=b-t+7.f;
    float sx=width/2070.f,sy=height/250.f;
    if(r.place(bg,(l+h)*.5f-960.f*sx,b-19.f-1080.f*sy,sx,sy)){
        LOG_ONCE("Focus47 measured subtitle native background %.1f x %.1f l%f t%f b%f",width,height,l,t,b);
    }
}
