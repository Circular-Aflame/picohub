#pragma once
#include <cmath>
#include <cstring>
namespace stablevp {
// Input VP is view * projection. Remove only the subpixel offset of THIS eye
// before keeping its history. Leave current raster samples and DLSS jitter intact.
inline bool remove(const float* block,const float* t,float* clean){
 const float* p=block+48;
 if(!(std::abs(p[11]+1.f)<1e-5f && std::abs(p[15])<1e-6f &&
      t[1]>t[0] && t[2]>t[3] &&
      std::abs(std::abs(p[0])*(t[1]-t[0])-2.f)<1.e-4f &&
      std::abs(std::abs(p[5])*(t[2]-t[3])-2.f)<1.e-4f))return false;
 const float dx=p[8]+p[11]*p[0]*(t[1]+t[0])*.5f;
 const float dy=p[9]+p[11]*p[5]*(t[2]+t[3])*.5f;
 if(!(std::abs(dx)<.0015f && std::abs(dy)<.0015f))return false;
 const float* view=block+16;
 for(int r=0;r<16;r+=4)for(int k=0;k<4;k++){
    float total=0;for(int j=0;j<4;j++)total+=view[r+j]*p[4*j+k];
    if(!(std::abs(total-block[r+k])<.00005f*(1+std::abs(block[r+k]))))return false;
 }
 std::memcpy(clean,block,64);
 for(int r=0;r<16;r+=4){
    clean[r]-=view[r+2]*dx;clean[r+1]-=view[r+2]*dy;
 }
 return true;
}
}
