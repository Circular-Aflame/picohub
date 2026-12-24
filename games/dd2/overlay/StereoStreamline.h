#pragma once
#include <cstdint>
namespace stereo {
bool Prepare();
void BeginPass();
bool Faulted();
void Fault(const char* reason);
bool PassOK(uint64_t seq,uint32_t epoch,int eye);
void NoteCopy(uint64_t seq,uint64_t fence);
void ReleaseInactive();
}
