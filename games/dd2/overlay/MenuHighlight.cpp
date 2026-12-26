// DD2VR narrow target selection fix. See TLin-Y, DD2_ARFix.cpp, InstallHighlightFix.
// Unlike the desktop mod the 16:9 mirror is not the drawing surface here.
#include <atomic>
#include <cmath>
#include <cstring>
#include "safetyhook.hpp"
#include "log.h"
#include "UiTick48.h"
#include "scan.h"

namespace {
using u64 = std::uint64_t;
std::atomic<u64> target{}, lastHit{};
std::atomic<unsigned> corrected{}, mismatches{};
std::atomic<float> observed{};
SafetyHookMid selection;

void onSelection(SafetyHookContext& frame) noexcept {
    const u64 wh = target.load(std::memory_order_relaxed);
    if (!wh) return;
    const float w = float(wh >> 32), h = float(unsigned(wh));
    const float native = frame.xmm0.f32[0];
    const float y = frame.xmm6.f32[0];
    const float scale = (9.f * w) / (16.f * h);
    if (!(scale > 0.1f && scale < 1.f - 0.01f * (9.f/16.f))) return;
    // A different (e.g. off-screen 16:9) view must not be corrected twice.
    if (!(std::fabs(native - scale) < .01f) || !std::isfinite(y)) {
        observed.store(native,std::memory_order_relaxed);
        ++mismatches;
        return;
    }
    // The native answer rows already have the correct vertical spacing.
    // Fix the squashed horizontal axis while leaving their Y values alone.
    // This runs before the two draw jobs and never moves a live GUI panel.
    const float mapped = ui48::cursorY(y,scale,ui48::talking());
    if (!std::isfinite(mapped)) return;
    frame.xmm0.f32[0] = 1.f;
    frame.xmm6.f32[0] = mapped;
    lastHit.store(wh,std::memory_order_relaxed);
    ++corrected;
}

bool constantIs(uintptr_t at, double value) {
    const auto addr = reinterpret_cast<const void*>(scan::Rip(at,4,8));
    if (!scan::Readable(addr,sizeof(double))) return false;
    double x;
    std::memcpy(&x,addr,sizeof x);
    return x == value;
}
}

void MenuTarget(unsigned w, unsigned h, bool connected) {
    target.store(connected && w && h ? (u64(w)<<32)|h : 0, std::memory_order_relaxed);
}

void MenuReport() {
    const unsigned n = corrected.exchange(0), skip = mismatches.exchange(0);
    static u64 reported = 0;
    static bool warned = false;
    const auto wh = lastHit.load();
    if (n && wh && wh != reported) {
        reported = wh;
        LOGI("MenuAlign: applied on %ux%u, native factor %.6f, %u selections in sample",
             unsigned(wh>>32),unsigned(wh),9.0*unsigned(wh>>32)/(16.0*unsigned(wh)),n);
    }
    if (skip && !warned) {
        warned = true;
        LOGW("MenuAlign: skipped other canvas, native %.6f, %u in sample", double(observed.load()),skip);
    }
}

void InstallMenuHighlight() {
    try {
        const auto site = scan::One("DD2 menu selection",
            "4C 8D B4 24 ?? ?? ?? ?? C4 C1 6A 5A 46 04 C5 BB 59 0D ?? ?? ?? ?? C5 FB 59 05 ?? ?? ?? ?? C5 F3 5E C0 C5 FB 5A C0 C5 C2 59 C0 C5 FB 10 8B D0 01 00 00");
        if (!site || !constantIs(site+14,9.) || !constantIs(site+22,16.)) {
            LOGW("MenuAlign: unexpected game code, skipped");
            return;
        }
        selection = safetyhook::create_mid(reinterpret_cast<void*>(site+38),onSelection);
        if (selection) LOGI("MenuAlign: installed, awaiting narrow XR selection");
        else LOGW("MenuAlign: unavailable, no change");
    } catch (...) {
        LOGW("MenuAlign: install exception, no change");
    }
}
