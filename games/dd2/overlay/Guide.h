#pragma once
// Included inside panel's private namespace. Only the editor uses this face.
ImFont* helpFace=nullptr;
void LoadGuide(ImGuiIO& io,const std::string& path){
    if(path.empty())return;
    static ImVector<ImWchar> ranges;
    if(ranges.empty()){
        ImFontGlyphRangesBuilder b;
        b.AddRanges(io.Fonts->GetGlyphRangesDefault());
        b.AddText(
#include "Glyphs.h"
        );
        b.AddText("锁定圈目标微调跟随左右上下握把连续抓帧采集按杆组合按住短按试拍画质同帧双眼深度重建切换扳机回到操作角色后退出");
        b.BuildRanges(&ranges);
    }
    ImFontConfig config;config.OversampleH=2;config.OversampleV=1;
    helpFace=io.Fonts->AddFontFromFileTTF(path.c_str(),42.f,&config,ranges.Data);
}
const char* titleOf(int i){
    static const char* zh[]={"镜头","小地图","技能","指令","血条","随从名牌","敌人血条","对白","交互","锁定圈"};
    return helpFace?zh[i]:layout::label(i);
}
void DrawGuide(const layout::GuideFrame& f){
    using namespace layout;
    const auto& e=f.state;
    int id=e.selected;
    bool zh=helpFace!=nullptr,cam=id==Camera,badge=plate(id);
    bool rightPad=InterlockedCompareExchange(&rightHandGuide,0,0)!=0 && picopad::Available();
    bool canExit=InterlockedCompareExchange(&ready,0,0)!=0;
    const auto& profile=e.values;
    auto a=presented(id,profile.row[id<0?0:id]);
    auto d=ImGui::GetBackgroundDrawList();
    ImFont* font=zh?helpFace:g_fontTitle;
    const ImU32 white=IM_COL32(252,248,235,255),gold=IM_COL32(255,211,124,255);
    const ImU32 pale=IM_COL32(202,220,237,255),bg=IM_COL32(10,18,29,244);
    const ImU32 mint=IM_COL32(139,244,206,255),red=IM_COL32(255,160,148,255);
    auto text=[&](float x,float y,float width,float size,ImU32 col,const char* s){
        float w=font->CalcTextSizeA(size,10000.f,0,s).x;
        if(w>width){size*=width/w;w=width;}
        d->AddText(font,size,{x+(width-w)*.5f,y-size*.5f},col,s);
    };
    char row[256]{};
    auto hint=e.error?Hint::None:f.note.kind;
    const char* msg=nullptr;
    switch(hint){
        case Hint::Welcome:msg=rightPad?(zh?"握把 + 短按摇杆，松开进入镜头和界面调整":"Grip + short stick click to edit"):(zh?"同时按下 L3 + R3 约 0.2 秒后松开，调整镜头和界面":"Tap L3 + R3 for 0.2 s to edit camera and HUD");break;
        case Hint::Release:msg=zh?"松开按键和扳机，摇杆回中后继续":"Release buttons and triggers, center both sticks";break;
        case Hint::Saved:msg=zh?"已保存镜头和界面设置":"Camera and HUD saved";break;
        case Hint::Cancel:msg=zh?"已取消本次调整":"Changes discarded";break;
        case Hint::TimedOut:msg=zh?"90 秒未操作，已取消调整":"Changes discarded after 90 s idle";break;
        case Hint::Reset:msg=zh?"当前项已重置，按 A 保存":"Item reset   A to save";break;
        case Hint::Centered:msg=zh?"镜头已对准角色中线":"Camera centered";break;
        case Hint::Shoulder:msg=zh?"已恢复原来的横向偏移":"Shoulder offset restored";break;
        case Hint::Located:msg=zh?"已移到视线中央，按 A 保存":"Centered here   A to save";break;
        case Hint::NoPose:msg=zh?"暂时无法定位，稍后再按 RB":"Tracking unavailable   Retry RB";break;
        case Hint::Tilt:msg=zh?"正值向下看，负值向上看":"Positive tilt looks down";break;
        case Hint::Limit:msg=zh?"已到调节上限或下限":"Adjustment limit reached";break;
        case Hint::Near:case Hint::Far:
            snprintf(row,sizeof row,zh?"%s    镜头前后偏移 %+.2f 米    进入调整按 A 保存":"%s    Back offset %+.2f m    Save in editor",
                     hint==Hint::Near?(zh?"拉近":"Nearer"):(zh?"拉远":"Farther"),profile.row[Camera].z);
            msg=row;break;
        case Hint::Waiting:msg=zh?"等待同一机位的双眼画面":"Waiting for a stereo pair";break;
        case Hint::Writing:msg=zh?"正在保存双眼截图":"Writing stereo screenshot";break;
        case Hint::Photo:msg=zh?"双眼截图已保存到游戏目录":"Stereo PNG saved next to DD2.exe";break;
        case Hint::PhotoFailed:msg=zh?"截图未保存，请重试":"Screenshot failed   Retry";break;
        case Hint::Busy:msg=zh?"上一张仍在保存，稍后再试":"Still saving   Retry later";break;
        case Hint::PadOff:msg=zh?"游戏未检测到手柄，请唤醒手柄":"No controller   Wake your gamepad";break;
        case Hint::PadSeen:msg=zh?"已识别手柄，轻推摇杆确认输入":"Controller detected   Move a stick to verify";break;
        case Hint::PadInput:msg=zh?"游戏已收到手柄输入":"Controller input received";break;
        case Hint::Picture:msg=zh?"已切换画面，按 A 保存":"Changed   A to save";break;
        case Hint::ExitFailed:msg=!canExit?(zh?"回到角色操作后再退出":"Return to gameplay before exiting"):(zh?"未能发送退出请求":"Close unavailable");break;
        case Hint::Closing:msg=zh?"已请求退出游戏，等待游戏关闭":"Exit requested   Waiting for DD2";break;
        default:break;
    }
    if(e.error)msg=zh?"保存失败，按 A 重试或 B 取消":"Save failed   A retry   B cancel";
    char progress[96]{};
    LONG left=InterlockedCompareExchange(&captureSequence::remaining,0,0);
    if(left>0){
        snprintf(progress,sizeof progress,zh?"连续截图 %ld / 6 已采集":"Sequence %ld / 6 captured",captureSequence::Count-left);
        msg=progress;
    }
    bool bad=e.error || hint==Hint::NoPose || hint==Hint::PhotoFailed || hint==Hint::ExitFailed;
    if(id<0){
        if(!msg)return;
        d->AddRectFilled({12,8},{1268,126},bg,22);
        text(28,45,1224,49,bad?red:gold,msg);
        text(28,96,1224,35,pale,padNote(hint)?
            (zh?"断连后自动重新检测，不需要重启模组":"Automatic detection after reconnect"):hint==Hint::Welcome?
            (rightPad?(zh?"握把 + 短按杆进入调整":"Grip + stick click to edit"):(zh?"短按打开调整界面    长按半秒打开 DD2VR 菜单":"Short press for layout    Hold 0.5 s for DD2VR")):
            (rightPad?(zh?"握把 + 短按杆进入调整":"Grip + stick click to edit"):(zh?"短按 L3 + R3 进入调整":"Tap L3 + R3 to edit")));
        return;
    }
    d->AddRectFilled({7,6},{1273,374},bg,20);
    if(e.confirmExit){
        d->AddRect({7,6},{1273,374},red,20,0,3);
        text(25,59,1230,57,red,zh?"退出《龙之信条 2》到桌面？":"Exit Dragon's Dogma 2 to desktop?");
        text(25,133,1230,41,white,zh?"此操作不会主动保存进度或本次调整":"This does not save game progress or layout changes.");
        text(25,190,1230,39,pale,zh?"请先在游戏中存档，等保存图标消失后再退出":"Save in game first. Wait for the save icon to disappear.");
        text(25,268,1230,47,gold,zh?"按住 A  1.2 秒退出游戏      B 返回调整":"Hold A for 1.2 s to exit      B to go back");
        d->AddRectFilled({118,318},{1162,338},IM_COL32(61,72,84,255),9);
        if(e.holdPct)d->AddRectFilled({118,318},{118.f+10.44f*e.holdPct,338},gold,9);
        return;
    }
    d->AddRect({7,6},{1273,374},IM_COL32(182,150,94,225),20,0,2);
    for(int i=0;i<Count;i++){
        float x=19+i*124.f;
        if(i==id)d->AddRectFilled({x,14},{x+124,68},gold,10);
        text(x+4,41,116,36,i==id?IM_COL32(25,24,21,255):pale,titleOf(i));
    }
    if(cam)
        snprintf(row,sizeof row,zh?"%s   横移 %+.2f   高度 %+.2f   前后 %+.2f 米   倾角 %+.0f°   跟随 %.1f 米":"%s   X %+.2f   Y %+.2f   Z %+.2f m   Tilt %+.0f deg   Step %.1f m",
                 profile.centered?(zh?"居中":"Center"):(zh?"偏移":"Offset"),profile.centered?0.f:a.x,a.y,a.z,profile.tilt,a.size);
    else if(badge)
        snprintf(row,sizeof row,zh?"横移 %+.2f 米    高度 %+.2f 米    大小 %.2fx    距离跟随角色":"X %+.2f m    Height %+.2f m    Size %.2fx    Auto depth",a.x,a.y,a.size);
    else
        snprintf(row,sizeof row,zh?"水平 %+.0f°    垂直 %+.0f°    距离 %.2f 米    大小 %.2fx":"Yaw %+.0f    Pitch %+.0f    Distance %.2f m    Size %.2fx",a.x*57.29578f,a.y*57.29578f,a.z,a.size);
    text(23,98,1234,38,gold,row);
    d->AddLine({28,127},{1252,127},IM_COL32(110,129,146,166),2);
    auto key=[&](float x,float y,float w,float kw,const char* k,const char* what,ImU32 tint){
        d->AddRectFilled({x,y-23},{x+kw,y+23},IM_COL32(41,56,74,255),10);
        text(x+4,y,kw-8,38,tint,k);
        text(x+kw+5,y,w-kw-10,38,white,what);
    };
    key(30,161,370,rightPad?175:130,rightPad?(zh?"按杆 + 左右":"Click + L/R"):(zh?"方向键":"D-pad"),zh?"切换项目":"Select",pale);
    key(420,161,394,112,rightPad?(zh?"摇杆":"Stick"):(zh?"左杆":"L"),zh?"左右移  调高度":"Move / height",pale);
    key(830,161,420,rightPad?230:164,rightPad?(zh?"握把 + 左右":"Grip + L/R"):(zh?"右杆左右":"R L/R"),cam?(zh?"跟随距离":"Step distance"):(zh?"缩小 / 放大":"Size - / +"),pale);
    if(cam){
        key(30,221,370,rightPad?175:130,rightPad?(zh?"握把 + 按杆":"Grip + click"):"L3",zh?"切换居中":"Center",mint);
        key(420,221,394,rightPad?175:147,rightPad?(zh?"按杆 + 上下":"Click + U/D"):"LB / RB",zh?"仰视 / 俯视":"Tilt - / +",mint);
    }else if(!badge){
        key(30,221,784,rightPad?220:130,rightPad?(zh?"按杆 + 下":"Click + Down"):"RB",zh?"看向目标位置，按一下移到视线中央":"Center here at current gaze",mint);
    }else if(id==TargetRing)text(30,221,784,36,pale,zh?"锁定圈跟随目标，摇杆微调":"Tracks target   Stick to trim");
    else text(30,221,784,36,pale,zh?"名牌和血条自动跟随，右杆上下无操作":"Labels follow actors   Vertical zoom disabled");
    if(!badge)key(830,221,420,rightPad?220:164,rightPad?(zh?"握把 + 上下":"Grip + U/D"):(zh?"右杆上下":"R U/D"),zh?"上拉近  下推远":"Near / far",pale);
    key(30,282,292,62,"A",zh?"保存调整":"Save edits",mint);
    key(330,282,292,62,"B",zh?"取消调整":"Cancel",red);
    key(632,282,292,rightPad?145:62,rightPad?(zh?"握把 + A":"Grip + A"):"X",zh?"重置本项":"Reset",IM_COL32(125,194,255,255));
    key(934,282,316,rightPad?145:62,rightPad?(zh?"握把 + B":"Grip + B"):"Y",zh?"双眼截图":"Stereo PNG",gold);
    key(30,340,335,rightPad?145:111,rightPad?(zh?"按杆 + A":"Click + A"):"View",profile.clear==2?(zh?"画面  舒适":"Comfort"):
        profile.clear==1?(zh?"画面  清晰":"Clear"):(zh?"画面  原版":"Original"),pale);
    char cinemaHint[160]{};
    if(!msg && !rightPad && !cam)msg=zh?"同帧双眼    View + Y 连拍":"Stereo    View + Y burst";
    if(!msg && rightPad && !cam)msg=zh?"按杆+B 连拍":"Click+B burst";
    if(cam && !msg){
        const char* hintText=rightPad?
            (zh?"平面 %.1f 米  握把+扳机近  扳机远  按杆+B 连拍":"Screen %.1f m   Grip+trigger near   Trigger far   Click+B burst"):
            (zh?"平面 %.1f 米  LT 近  RT 远  View+Y 连拍":"Screen %.1f m   LT near   RT far   View+Y burst");
        snprintf(cinemaHint,sizeof cinemaHint,hintText,profile.distance(screenDefault()));
        msg=cinemaHint;
    }
    if(!msg)msg=cam?(zh?"按 View 对比画面，A 保存":"View compares   A saves"):
        (zh?"金框为当前项，游戏仍在运行":"Gold marks selection   Game is live");
    text(377,340,526,36,bad?red:hint==Hint::None?pale:mint,msg);
    key(930,340,320,133,rightPad?(zh?"短按杆":"Tap stick"):"Menu",canExit?(zh?"退出游戏":"Exit game"):(zh?"暂不能退出":"Exit unavailable"),canExit?red:pale);
}
