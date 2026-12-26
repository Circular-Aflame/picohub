#pragma once
#include <cwchar>
#include <openxr/openxr.h>
namespace pico_retry {
inline bool manifest(const wchar_t *path) {
    if(!path || !*path) return false;
    auto name=path;
    for(auto p=path; *p; ++p) if(*p==L'\\'||*p==L'/')name=p+1;
    return _wcsicmp(name,L"picostreaming-openxr.json")==0;
}
inline bool transient(XrResult r){
    switch(r){
        case XR_ERROR_INITIALIZATION_FAILED: case XR_ERROR_RUNTIME_UNAVAILABLE:
        case XR_ERROR_RUNTIME_FAILURE: case XR_ERROR_FORM_FACTOR_UNAVAILABLE:
        case XR_ERROR_INSTANCE_LOST: case XR_ERROR_SESSION_LOST: return true;
        default: return false;
    }
}
inline bool retry(bool pico,bool first,XrResult r){
    // Preserve existing reconnect policy for unrelated runtimes.
    return pico ? transient(r) : !first;
}
}
