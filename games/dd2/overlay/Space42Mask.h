#pragma once
namespace space42 {
inline bool hidden(unsigned w,unsigned tile,unsigned x,int eye){
 if(w<1600 || w>8192 || !tile || tile>64 || x*tile>=w || (eye!=0 && eye!=1))return false;
 // 14.843% geometric crop. Keep at least 64 full-resolution input pixels.
 unsigned guard=(w*23u+999u)/1000u+4u;
 unsigned limit=(w*148u)/1000u-(guard>64u?guard:64u);
 return eye==0 ? x*tile>=w-limit : (x+1)*tile<=limit;
}
}
