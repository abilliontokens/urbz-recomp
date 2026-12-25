// World visibility and cinematic masks for the USA default.xbe.
#include <cmath>
#include <cstdlib>
#include <cstring>
#include "app/app.h"
#include "cpu/x86_ops.h"
#include "core/log.h"

namespace {
bool Original(const char* key) {
    const char* value = std::getenv(key);
    return value && value[0] && std::strcmp(value, "0") != 0;
}
}

// RebuildView: the original derives its screen matrices from +0x220 and +0x230,
// but derives the frustum corners/planes from the independent clip bounds
// +0x64/+0x68/+0x6C/+0x70 and the inverse projection at +0x1A0.
// Expanding only the latter admits objects in the already-widened host frame.
// It neither changes projection/FOV nor any 2D screen transform or UI coordinate.
// Only the current world camera's perspective view, at camera+0x14, qualifies.
X86_FUNC(__imp__sub_0019CE90);
X86_FUNC(sub_0019CE90) {
    const uint32_t view = ctx.esi;
    const uint32_t camera = X86_MEM32(0x35A95Cu);
    const float widen = app::AspectWiden();
    const bool world = camera >= 0x10000u && view == camera + 0x14u;
    const bool perspective = world && std::fabs(X86_MEMF32(view + 0x19Cu)) < 1e-6f &&
        std::fabs(X86_MEMF32(view + 0x18Cu)) > 0.5f;
    const float left = world ? X86_MEMF32(view + 0x64u) : 0.0f;
    const float right = world ? X86_MEMF32(view + 0x6Cu) : 0.0f;
    // A split-screen or thumbnail view retains the original culling bounds.
    const bool full_width = std::fabs(left) < 1e-5f && std::fabs(right - 1.0f) < 1e-5f;
    static const bool disabled = Original("URBZ_ORIGINAL_WORLD_CULLING");
    if (!disabled && perspective && full_width && std::isfinite(widen) && widen > 1.0001f) {
        const float extra = (widen - 1.0f) * 0.5f;
        X86_MEMF32(view + 0x64u) = left - extra;
        X86_MEMF32(view + 0x6Cu) = right + extra;
        __imp__sub_0019CE90(ctx, base);
        X86_MEMF32(view + 0x64u) = left;
        X86_MEMF32(view + 0x6Cu) = right;
        static bool logged = false;
        if (!logged) {
            logged = true;
            LOGI("ultrawide: world frustum widened %.6f; screen matrices and menu coordinates unchanged", widen);
        }
        return;
    }
    __imp__sub_0019CE90(ctx, base);
}

// DrawCinematicMask: only runs for a live cinematic (owner+0x160) with its
// mask flag (owner+0x221). It submits exactly two black screen rectangles.
// The camera animation, scene, dialogue, and general quad batcher are untouched.
X86_FUNC(__imp__sub_000247E0);
X86_FUNC(sub_000247E0) {
    static const bool original = Original("URBZ_ORIGINAL_LETTERBOX");
    if (original) { __imp__sub_000247E0(ctx, base); return; }
    const uint32_t owner = ctx.eax;
    if (X86_MEM32(owner + 0x160u) && X86_MEM8(owner + 0x221u)) {
        static bool logged = false;
        if (!logged) {
            logged = true;
            LOGI("ultrawide: suppressed native cinematic top/bottom masks");
        }
    }
    ctx.esp += 4;  // plain ret, no stack arguments
}
