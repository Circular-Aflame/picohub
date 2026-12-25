#include <windows.h>
#include <xinput.h>
#include <cassert>
#include <cstdio>
#include "Edit.h"
#include "Hold.h"
#include "Cadence.h"
int main(){
 using namespace layout;
 Editor e;ready=1;
 XINPUT_GAMEPAD g{};unsigned long long time=100;
 auto key=[&](WORD w,int ms=15){g.wButtons=w;time+=ms;e.poll(true,true,0,g,time);};
 auto tap=[&](WORD w){key(w);key(0);};
 auto toggle=[&](){key(0xC0);key(0,190);key(0);};
 auto left=[&](){tap(4);};auto right=[&](){tap(8);};
 key(0xC0);key(0,620);assert(!open());toggle();assert(open()&&blocked==0);
 for(int i=0;i<Count;i++){assert(read().selected==i);printf("%s ",label(i));right();}
 assert(read().selected==0);left();assert(read().selected==Count-1);
 tap(2);assert(read().selected==0);tap(1);assert(read().selected==Count-1);
 tap(XINPUT_GAMEPAD_Y);assert(capture==1);tap(XINPUT_GAMEPAD_B);assert(!capture&&!open()&&blocked==-1);
 toggle();for(int k=0;k<Pawn;k++)right();
 float start=read().values.row[Pawn].y;
 g.sThumbLY=28000;for(int i=0;i<30;i++)key(0);
 g.sThumbLY=0;float top=read().values.row[Pawn].y;assert(top>start);
 tap(XINPUT_GAMEPAD_A);assert(!open()&&fabsf(load().row[Pawn].y-top)<.0001f);
 toggle();e.poll(false,true,0,g,time+=10);assert(!open()&&blocked==-1);
 puts("\nPASS D-pad wrap in all directions, isolated save, cancel, paired grab request, loss of focus");

#include "checks.inc"
#include "focus.inc"
 {
  GuideDock dock;State u{};u.selected=Map;
  u.values.row[Map].y=.32883f;assert(dock.offset(u)<0);
  u.values.row[Map].y=.085f;assert(dock.offset(u)<0);
  u.values.row[Map].y=0;assert(dock.offset(u)>0);
  u.values.row[Map].y=.085f;assert(dock.offset(u)>0);
  u.selected=Pawn;u.values.row[Pawn].y=.51f;assert(dock.offset(u)<0);
  u.selected=Camera;assert(dock.offset(u)>0);
  puts("PASS guide placement for high minimap and pawn tags, no repeated flips near center");
 }
 {
  toggle();assert(read().selected==Camera);
  tap(XINPUT_GAMEPAD_RIGHT_SHOULDER);assert(message().kind==Hint::Tilt);
  tap(XINPUT_GAMEPAD_X);assert(message().kind==Hint::Reset);
  right();assert(message().kind==Hint::None);
  setRoom(Room{});tap(XINPUT_GAMEPAD_RIGHT_SHOULDER);assert(message().kind==Hint::NoPose);
  Room pose{};pose.valid=true;pose.look={0,0,-1};pose.generation=serial;pose.time=GetTickCount64();
  setRoom(pose);tap(XINPUT_GAMEPAD_RIGHT_SHOULDER);assert(message().kind==Hint::Located);
  tap(XINPUT_GAMEPAD_Y);assert(message().kind==Hint::Waiting && capture==1);
  key(0,3700);assert(message().kind==Hint::PhotoFailed && !capture);
  tap(XINPUT_GAMEPAD_B);assert(message().kind==Hint::Cancel && !open());
  toggle();tap(XINPUT_GAMEPAD_A);assert(message().kind==Hint::Saved && !open());
  toggle();key(0,91000);assert(!open() && message().kind==Hint::TimedOut);
  key(0);publish(cfg);
  puts("PASS action hints, stale pose rejection, stereo timeout, save, cancel, idle");
 }
 {
  static int requests=0;e.requestExit=[](){requests++;return true;};
  auto holdA=[&](int count){for(int i=0;i<count;i++)key(XINPUT_GAMEPAD_A,50);};
  toggle();assert(read().values.clear==1);
  tap(XINPUT_GAMEPAD_RIGHT_THUMB);assert(read().values.clear==1);
  tap(XINPUT_GAMEPAD_BACK);assert(read().values.clear==2);tap(XINPUT_GAMEPAD_B);
  assert(read().values.clear==1);
  toggle();tap(XINPUT_GAMEPAD_BACK);tap(XINPUT_GAMEPAD_A);assert(load().clear==2);
  toggle();tap(XINPUT_GAMEPAD_BACK);tap(XINPUT_GAMEPAD_A);assert(!load().clear);
  toggle();tap(XINPUT_GAMEPAD_BACK);tap(XINPUT_GAMEPAD_A);assert(load().clear==1);
  toggle();key(XINPUT_GAMEPAD_START);
  holdA(30);assert(!requests && read().confirmExit);
  key(0);holdA(12);assert(read().holdPct>0);key(0);assert(!read().holdPct);
  holdA(14);assert(!requests);key(0);tap(XINPUT_GAMEPAD_B);assert(open() && !read().confirmExit);
  tap(XINPUT_GAMEPAD_START);key(0,12100);assert(!read().confirmExit && open());
  tap(XINPUT_GAMEPAD_START);holdA(18);key(XINPUT_GAMEPAD_A,500);holdA(15);assert(!requests);
  e.poll(false,true,0,g,time+=15);assert(!open() && !requests);key(0);
  toggle();tap(XINPUT_GAMEPAD_START);holdA(15);e.poll(true,false,0,g,time+=15);
  assert(!open() && !requests);key(0);
  toggle();tap(XINPUT_GAMEPAD_START);holdA(40);assert(!open() && requests==1);key(0);
  toggle();e.requestExit=[](){return false;};tap(XINPUT_GAMEPAD_START);holdA(25);
  assert(open() && !read().confirmExit && message().kind==Hint::ExitFailed);key(0);tap(XINPUT_GAMEPAD_B);
  publish(cfg);puts("PASS picture save/cancel, exit hold, gap, timeout, focus loss, disconnect, one-shot close/failure");
 }
 {
    calm::Cadence c;
    auto feed=[&](int hz,int seconds,double requested,bool eligible=true){
        static ULONGLONG t=1000;
        for(int i=0;i<hz*seconds;i++)c.sample(t+1000ULL*i/hz,eligible,requested);
        t+=seconds*1000;return c.slow;
    };
    assert(!feed(90,5,72));assert(!feed(73,2,72));assert(feed(73,3,72));
    assert(!feed(90,2,72));assert(!feed(72,4,90));assert(!feed(73,5,72,false));
    puts("PASS only sustained 72 Hz request and observed cadence engage 72, return to 90");
 }
#include "walk.inc"
