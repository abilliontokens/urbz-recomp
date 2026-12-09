// Hooks for default.xbe. A strong definition replaces the recompiled function at that address.
//
// The addresses in these comments are the USA image's; region.h maps every one the code uses to the
// European image, and the hooks name their functions through it (URBZ_FN_*, URBZ_ORIGINAL).
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <set>
#include <vector>

#include "cpu/x86_ops.h"
#include "game/region.h"
#include "xdk/hle.h"

// the frame step the engine is working with, seconds, published by sub_0018E360 below
namespace {
std::atomic<double> g_dt{1.0 / 60.0};

// Each frame-rate wrapper below can be switched off for the run, so a defect can be bisected
// against the stock behaviour without a rebuild: URBZ_NO_STEP (the frame step itself),
// URBZ_NO_ZOOM (camera zoom rate), URBZ_NO_REPEAT (pad auto-repeat counts), URBZ_NO_UIGATE (the
// menu held-repeat gate). Off means the recompiled function runs exactly as the image wrote it.
bool HookOff(const char* name) {
    const char* v = std::getenv(name);
    return v && v[0] && std::strcmp(v, "0") != 0;
}
}  // namespace

// D3DDevice_InsertCallback(Flags, pCallback, Context) at 0x24E320.
//
// On the console this writes a callback token into the push buffer; the D3D interrupt handler runs
// pCallback(Context) once the GPU reaches it. The SDK has no push-buffer callback path - the tokens
// land in a scratch buffer that the renderer walks for draws only - so the callback never ran and
// the Renderer thread's command 5 (sub_001D4AE0) deadlocked the engine thread, which waits on the
// semaphore that callback releases (sub_001D2980 -> NtReleaseSemaphore).
//
// The host renderer has no GPU timeline the guest can be behind, so the callback is run immediately:
// by the time this returns, everything queued before it has been handed to the render thread.
HLE_STDCALL(D3DDevice_InsertCallback, 3) {
    uint32_t callback = a[1], context = a[2];
    if (callback != 0) ::kernel::CallGuest(ctx, callback, {context});
    return 0;
}

// The frame step, sub_0018E360(float elapsed_seconds), called once a frame from the frame tick
// sub_0018E480 at 0x18E4FF.
//
// The engine measures real time (the clock object at [0x358914] reads rdtsc through XAPI
// QueryPerformanceCounter over a fixed 733,333,333 Hz), but then quantises it:
//
//     ticks = clamp((int)(elapsed / [0x2F024C] + 0.5), 1, 15)     // 0x2F024C = 1/60 s
//     dt    = ticks * [0x2F024C]                                  // 0x18E580, into [0x2E2A80]
//
// [0x2E2A80] is the one delta the rest of the engine multiplies by - 97 reads in 63 functions -
// so with a 1/60 s tick and a floor of one tick, every frame shorter than 25 ms still advanced the
// game by a whole 1/60 s. Measured: at a 144 fps cap the attract loop, menus and city ran 2.4x
// fast (144 * 1/60 = 2.4 s of game time per real second).
//
// The tick is only the engine's own unit, so the host picks a finer one and writes back a
// seconds-per-tick that makes `ticks * [0x2F024C]` exactly the time that really passed. dt is then
// real seconds at any frame rate - 60, 144, 240 or uncapped - and the engine's own 0.25 s ceiling
// (15 ticks of 1/60 s) is kept, so a long stall still cannot advance the world in one jump.
//
// The European image ticks in 1/50 s instead ([0x2F190C] = 0.02, written once by its clock init), so
// stock it ran 1.2x fast at 60 fps and its ceiling is 15 * 0.02 = 0.3 s; the same host step makes it
// real time as well, with that ceiling (region::kFrameStepCeilingTicks).
//
// Nothing else depends on the unit: [0x2E2A7C] (the tick count) has one other reader,
// sub_001A7F80 at 0x1A7FAE, which forwards it only on the smoothing path the game never enables
// (clock+5 is cleared at 0x18E0E2 and again at 0x1B02EE), and the render thread's type 4 handler
// sub_001D44D0 discards that field anyway; the running total [0x358898] is copied to [0x3588BC]
// by the two pad polls and never read again.
X86_FUNC(URBZ_ORIGINAL(URBZ_FN_FRAME_STEP));
X86_FUNC(URBZ_FN_FRAME_STEP) {
    if (HookOff("URBZ_NO_STEP")) { URBZ_ORIGINAL(URBZ_FN_FRAME_STEP)(ctx, base); return; }
    constexpr double kTick = 0.001;  // seconds per tick, 1/60 before this
    // the engine's own ceiling of 15 ticks: 0.25 s at the USA build's 1/60, 0.3 s at the European 1/50
    constexpr int kMaxTicks = region::kFrameStepCeilingTicks;
    const float elapsed = X86_MEMF32(ctx.esp + 0x4u);
    // not (elapsed > 0): a NaN or a negative reading takes the smallest step, as the clamp did
    const double dt = elapsed > 0.0f ? std::min(double(elapsed), kMaxTicks * kTick) : kTick;
    const int ticks = std::clamp(int(dt / kTick + 0.5), 1, kMaxTicks);
    X86_MEMF32(region::kTickSeconds) = float(dt / ticks);  // ticks * this == the time that really passed
    X86_MEM32(region::kTickCount) = uint32_t(ticks);
    X86_MEM32(region::kTickTotal) = X86_MEM32(region::kTickTotal) + uint32_t(ticks);
    ctx.eax = uint32_t(ticks);
    g_dt.store(dt, std::memory_order_relaxed);
    ctx.esp += 8;  // ret 4
}

// Two subsystems step per call instead of per dt, so they sped up with the frame rate even once
// the frame step above was real: they are the only ones in the engine (every other consumer
// multiplies by the delta at [0x2E2A80]).

// The camera zoom, sub_0001FC20(camera in eax), called once a frame from the camera update
// sub_0001F4A0. It applies `distance(cam+0x450) -= rate * RY` with rate = [[cam+0x08]+0x54] = 1.3
// (0x1FCB2-0x1FCE7) and no frame-time factor at all, and its out-of-bounds dolly steps by the
// constant at [0x2E5DE8] = 0.1 per call. Both are per-frame rates meant for 60 fps, so the host
// scales them to the frame that really passed for the duration of the call and puts them back:
// zoom now moves at the same speed per second at 60, 144 or 240 fps.
X86_FUNC(URBZ_ORIGINAL(URBZ_FN_CAMERA_ZOOM));

// a rate that is not a plausible positive zoom speed, or a scale from a frame that was not a
// frame time: the original's own per-frame value is the right answer for both
bool rate_invalid(float rate, float scale) {
    return !(rate > 0.0f) || rate > 100.0f || !(scale > 0.0f) || scale > 16.0f;
}
X86_FUNC(URBZ_FN_CAMERA_ZOOM) {
    if (HookOff("URBZ_NO_ZOOM")) { URBZ_ORIGINAL(URBZ_FN_CAMERA_ZOOM)(ctx, base); return; }
    const float scale = float(g_dt.load(std::memory_order_relaxed) * 60.0);
    const uint32_t params = X86_MEM32(ctx.eax + 0x8u);
    // [cam+8] is only a valid params block on the paths where the original reads the rate out of
    // it, so a null one or an implausible rate has to mean "run the original untouched", not a
    // write into low guest memory or over whatever lives at that offset.
    if (params < 0x10000u || rate_invalid(X86_MEMF32(params + 0x54u), scale)) {
        URBZ_ORIGINAL(URBZ_FN_CAMERA_ZOOM)(ctx, base);
        return;
    }
    const float rate = X86_MEMF32(params + 0x54u);
    // only the rate: the out-of-bounds dolly at 0x1FE42 multiplies [0x2E5DE8] by the zoom delta
    // this scaling already produced, so scaling it too would make that move scale squared
    X86_MEMF32(params + 0x54u) = rate * scale;
    URBZ_ORIGINAL(URBZ_FN_CAMERA_ZOOM)(ctx, base);
    X86_MEMF32(params + 0x54u) = rate;
}

// Button auto-repeat, sub_0018D6D0(pad in eax). It counts each held button's timer down by one
// per call (0x18D6D0 onwards, reloading from the pad's delay byte +0x1D8 = 10 and rate byte
// +0x1D9 = 3). The pad manager sub_001929B0 polls every pad twice per frame (its two vtbl+0x54
// loops, both through sub_00192170, whose only call to here is at 0x1921A5), so on the console
// that is 120 calls a second per pad: repeat after 10/120 s, then every 3/120 s. Tied to calls,
// a 144 fps game repeats 2.4x too fast on the one widget that reads the repeat word
// (sub_0012E840's only consumer, sub_0012F2D0 mode 4). The counts are rescaled by this machine's
// call rate, which is 2 per frame - 2/(120 * frame dt) - so the original logic runs on every
// call, bits and all, at console timing. (An earlier version of this wrapper smoothed the gaps
// between all 8 calls a frame, which clustered back-to-back and made it 4-6x too slow instead.)
X86_FUNC(URBZ_ORIGINAL(URBZ_FN_PAD_REPEAT));
X86_FUNC(URBZ_FN_PAD_REPEAT) {
    if (HookOff("URBZ_NO_REPEAT")) { URBZ_ORIGINAL(URBZ_FN_PAD_REPEAT)(ctx, base); return; }
    const double calls_per_tick = 1.0 / (60.0 * g_dt.load(std::memory_order_relaxed));
    const uint32_t pad = ctx.eax;
    X86_MEM8(pad + 0x1D8u) = uint8_t(std::clamp(int(10.0 * calls_per_tick + 0.5), 1, 255));
    X86_MEM8(pad + 0x1D9u) = uint8_t(std::clamp(int(3.0 * calls_per_tick + 0.5), 1, 255));
    URBZ_ORIGINAL(URBZ_FN_PAD_REPEAT)(ctx, base);
}

// The menu held-repeat throttle, sub_0001D530(pad, direction), gated from the UI router
// sub_0001D630's held branch (calls at 0x1D630's 6390/6421/6452/6483 recompiled lines; the router
// posts the navigation event only when this returns 1). This is the repeat the player feels in
// every menu and on the Create-an-Urb name keyboard, which moves one cell per router event and
// has no timing of its own.
//
// It looks time-based but is not. It advances a global [0x378B60] by the honest clock delta at
// [0x358494], then adds `int([0x378B60] * 30)` - the *cumulative* tick count, clamped to 4 - into
// the direction's accumulator at [0x3584D8 + (pad*4+dir)*4], firing at the threshold in
// [0x3584B8 + ...] (22, then -3 per fire, floor 12). Adding a cumulative count once per call makes
// the rate quadratic in the call rate: simulated from the guest algorithm, about 8.8 repeats/s
// at 60 fps, 15.8/s at 144, 27.8/s at 240.
//
// So the host runs it at console cadence: per (pad, direction) the real frame delta is
// accumulated, and the original only runs once per 1/60 s, with [0x358494] - whose only reader
// in the image is this function - pinned to exactly 1/60 for that call and restored after. The
// guest logic then sees precisely what it saw on the console, at any frame rate. Skipped calls
// return 0 ("do not post") and pop the function's two stack arguments (ret 8).
X86_FUNC(URBZ_ORIGINAL(URBZ_FN_MENU_REPEAT_GATE));
X86_FUNC(URBZ_FN_MENU_REPEAT_GATE) {
    if (HookOff("URBZ_NO_UIGATE")) { URBZ_ORIGINAL(URBZ_FN_MENU_REPEAT_GATE)(ctx, base); return; }
    constexpr double kConsole = 1.0 / 60.0;
    const double dt = g_dt.load(std::memory_order_relaxed);
    // at or below the console's rate there is nothing to throttle: running the original on every
    // call with its own delta is exactly what the console did, and pinning the delta there would
    // advance its timer slower than real time
    if (dt >= kConsole) {
        URBZ_ORIGINAL(URBZ_FN_MENU_REPEAT_GATE)(ctx, base);
        return;
    }
    static double pending[16] = {};  // one accumulator per (pad, direction)
    const uint32_t key = (X86_MEM32(ctx.esp + 0x4u) & 3u) * 4u + (X86_MEM32(ctx.esp + 0x8u) & 3u);
    pending[key] += dt;
    if (pending[key] < kConsole) {
        ctx.eax = 0;
        ctx.esp += 12;  // ret 8
        return;
    }
    pending[key] -= kConsole;
    const float delta = X86_MEMF32(region::kMenuDelta);
    X86_MEMF32(region::kMenuDelta) = float(kConsole);
    URBZ_ORIGINAL(URBZ_FN_MENU_REPEAT_GATE)(ctx, base);
    X86_MEMF32(region::kMenuDelta) = delta;
}

// The idle auto-return, sub_0001F0E0(camera in ESI, one stack dword at [esp+4], ret 4). After two
// seconds without camera input (the countdown at cam+0x3C4, which already counts down by the frame
// delta) the camera eases back to its default distance. The easing *speed* at cam+0x3CC grows by
// [0x2E4D9C] = 0.05 per call at 0x1F295, and only then is the step dt-scaled (speed * [0x2E2A80] at
// 0x1F2B4), so the acceleration - not the velocity - was tied to the frame rate: the camera snapped
// back 2.4x harder at 144 fps. The same scaling is applied to the dead auto-yaw twin at [0x2E4D98]
// so it cannot come back wrong if its gate byte (byte_2E4D90) is ever set.
X86_FUNC(URBZ_ORIGINAL(URBZ_FN_CAMERA_IDLE));
X86_FUNC(URBZ_FN_CAMERA_IDLE) {
    if (HookOff("URBZ_NO_IDLECAM")) { URBZ_ORIGINAL(URBZ_FN_CAMERA_IDLE)(ctx, base); return; }
    const float scale = float(g_dt.load(std::memory_order_relaxed) * 60.0);
    const float zoom = X86_MEMF32(region::kIdleZoomAccel), yaw = X86_MEMF32(region::kIdleYawAccel);
    X86_MEMF32(region::kIdleZoomAccel) = zoom * scale;
    X86_MEMF32(region::kIdleYawAccel) = yaw * scale;
    URBZ_ORIGINAL(URBZ_FN_CAMERA_IDLE)(ctx, base);  // pops its own argument
    X86_MEMF32(region::kIdleZoomAccel) = zoom;
    X86_MEMF32(region::kIdleYawAccel) = yaw;
}

// The script-binding executor, sub_00173300(group entry on the stack, ret 4), pumped for every
// binding group by sub_00173D80 from the gameplay tick. For an analog binding it reads the pad's
// deadzoned stick float - `[pad+0x200]` is the history block, +0x28/+0x2C are LX/LY and
// +0x30/+0x34 RX/RY - and hands it to the bound handler as a displacement (`call [edx+0x30]` at
// 0x173488/0x1734A4) with no frame-time factor, so a handler that integrates it directly moves
// proportionally faster the higher the frame rate. The blue selection cursor is one such handler.
//
// Scaling the sticks for *every* group was tried and is wrong: walking goes through the same
// executor and its handler already applies its own frame time, so the scale corrected it twice -
// measured 5.0 units/s at 60 fps against 0.51 at 255 fps. The scale therefore applies only to
// handlers named in XBE_BIND_SCALE (comma-separated guest addresses of the `vtable+0x30` target),
// which is also how a handler is identified in the first place: XBE_BIND_LOG=1 reports each
// distinct handler the executor dispatches to, once, with its group and vtable.
X86_FUNC(URBZ_ORIGINAL(URBZ_FN_BINDING_EXECUTOR));
X86_FUNC(URBZ_FN_BINDING_EXECUTOR) {
    if (HookOff("URBZ_NO_BINDINGS")) { URBZ_ORIGINAL(URBZ_FN_BINDING_EXECUTOR)(ctx, base); return; }
    static const std::vector<uint32_t> scaled = [] {
        std::vector<uint32_t> v;
        const char* s = std::getenv("XBE_BIND_SCALE");
        for (const char* p = s; p && *p;) {
            char* end = nullptr;
            const unsigned long a = std::strtoul(p, &end, 0);
            if (end == p) break;
            if (a) v.push_back(uint32_t(a));
            p = *end ? end + 1 : end;
        }
        if (!v.empty()) LOGR("input: scaling %zu bound handler(s) by frame time", v.size());
        return v;
    }();
    static const bool log_handlers = [] {
        const char* s = std::getenv("XBE_BIND_LOG");
        return s && s[0] && std::strcmp(s, "0") != 0;
    }();

    const uint32_t group = X86_MEM32(ctx.esp + 0x4u);
    const uint32_t obj = group ? X86_MEM32(group + 0x18u) : 0;
    const uint32_t vt = obj ? X86_MEM32(obj) : 0;
    const uint32_t fn = vt ? X86_MEM32(vt + 0x30u) : 0;
    if (log_handlers && fn) {
        static std::mutex m;
        static std::set<uint32_t> seen;
        std::lock_guard lock(m);
        if (seen.insert(fn).second)
            LOGR("input: bound handler %08X (group %08X, object %08X, vtable %08X)", fn, group, obj, vt);
    }
    const bool scale_this = fn && std::find(scaled.begin(), scaled.end(), fn) != scaled.end();
    if (!scale_this) {
        URBZ_ORIGINAL(URBZ_FN_BINDING_EXECUTOR)(ctx, base);  // pops its own argument
        return;
    }
    const float scale = float(g_dt.load(std::memory_order_relaxed) * 60.0);
    uint32_t hist[4] = {};
    float saved[4][4];
    for (int i = 0; i < 4; i++) {
        const uint32_t pad = X86_MEM32(region::kPads + uint32_t(i) * 4u);
        hist[i] = pad ? X86_MEM32(pad + 0x200u) : 0;
        if (!hist[i]) continue;
        for (int a = 0; a < 4; a++) {
            saved[i][a] = X86_MEMF32(hist[i] + 0x28u + uint32_t(a) * 4u);
            X86_MEMF32(hist[i] + 0x28u + uint32_t(a) * 4u) = saved[i][a] * scale;
        }
    }
    URBZ_ORIGINAL(URBZ_FN_BINDING_EXECUTOR)(ctx, base);
    for (int i = 0; i < 4; i++) {
        if (!hist[i]) continue;
        for (int a = 0; a < 4; a++) X86_MEMF32(hist[i] + 0x28u + uint32_t(a) * 4u) = saved[i][a];
    }
}

// Shot-mode camera glide, sub_0001F320. It walks the camera position (cam+0x444/0x448/0x44C)
// toward its target by [0x2E4DA4] = 0.6 per call with no frame-time factor (0x1F426-0x1F469), so
// a scripted shot settled faster the higher the frame rate. Same treatment as the others.
X86_FUNC(URBZ_ORIGINAL(URBZ_FN_CAMERA_SHOT));
X86_FUNC(URBZ_FN_CAMERA_SHOT) {
    if (HookOff("URBZ_NO_SHOTCAM")) { URBZ_ORIGINAL(URBZ_FN_CAMERA_SHOT)(ctx, base); return; }
    const float scale = float(g_dt.load(std::memory_order_relaxed) * 60.0);
    const float step = X86_MEMF32(region::kShotStep);
    X86_MEMF32(region::kShotStep) = step * scale;
    URBZ_ORIGINAL(URBZ_FN_CAMERA_SHOT)(ctx, base);
    X86_MEMF32(region::kShotStep) = step;
}

// URBZ_UNLOCK_DISTRICTS=1: every city district is offered on the subway, so a district the save has
// not reached yet can be visited and measured. Unset (the default) the live update runs untouched.
//
// Where a district's "open" bit lives. The player family (class 0x2C5A88, built by sub_10B1B0)
// returns its progression flags from vfunc +0x90 (sub_10B1A0: `lea eax, [ecx+18FCh]`): an object
// with vtable 0x2C34D0 holding 39 int16 words from +4 (GetWord sub_BC9A0, SetWord sub_BC9B0),
// serialised into SaveGame with the family (sub_10B370 -> flags vfunc +0x18).
// - The subway: "Take Subway" runs transition_sg's SG_I_LeavePlayer; its check tree
//   SG_I_LeavePlayer_TEST (edithtre.arc) walks locations 1..12 and lists each one, except the
//   current, that global tree 0x105 "GL_Is Location Unlocked for Me?" accepts. That tree tests
//   `flags word 18, flag param0` through operand scope 0x28 (player 1's family flags, resolved at
//   0xF602A: GetFamily([0x35AB10])->vfunc+0x90->GetWord(18)), and Edith flags are 1-based
//   (Expression op 8, sub_F4740: `x & (1 << (n - 1))`), so location n is bit n-1 of word 18.
// - The game's own reward sets the same bits: "Do District Reward" (unlock_system_sg) runs the
//   unlock primitive (opcode 56, sub_F2230) on Respect goal 44+n, "Hidden - <district>" in the
//   urbzui HouseData table, whose goal bit is n in word 0 (the bit the Goals screen reads,
//   GOL_lot_unlock via sub_13D810); setting it cascades reward type 3, index n, into word 18
//   bit n (sub_F1EF0 case 3).
// Locations 1..9 are Neon East, Cozmo Street, Diamond Heights, South Side Bridge, 125th Street,
// Gasoline Row, Central Station, Kicktail Park, The Foundry (global BCON 0x116 "Locations - Index";
// the same order as the cam_intro table at 0x2E1C34 and housepre%02d), so the host ORs 0x1FF into
// words 0 and 18: exactly what that primitive leaves behind for the nine districts.
//
// The hook site, sub_000988B0, is the per-frame update the play states share (controller states
// 0x0A, 0x0E, 0x10, 0x13 and 0x2E from sub_AA260; their updates sub_A5EC0, sub_9A330, sub_ABEE0
// and sub_9ED70 call it first), on the game thread, so no guest code is touching the flags; the
// check is idempotent and logs only when it changes something, which also covers a save loaded
// later in the session. The flags are save state: a SaveGame written afterwards keeps the
// districts open, so run this against a copy of hdd\.
namespace {
void UnlockDistricts(uint8_t* base) {
    constexpr uint16_t kDistricts = 0x1FF;  // locations 1..9, bits 0..8
    const uint32_t hood = X86_MEM32(region::kNeighborhood);  // the neighborhood, set by sub_BC620
    if (!hood) return;
    // its families, the vector GetFamily (sub_CA4C0) walks
    const uint32_t first = X86_MEM32(hood + 0x1B8u), last = X86_MEM32(hood + 0x1BCu);
    if (last < first || last - first > 0x400u || (last - first) % 4u) return;
    for (uint32_t player = 0; player < 2; player++) {
        const uint32_t id = X86_MEM32(region::kPlayerIds + 4u * player);  // [0x35AB10] player 1, [0x35AB14] player 2
        if (!id) continue;
        uint32_t flags = 0;
        for (uint32_t it = first; it != last && !flags; it += 4u) {
            const uint32_t family = X86_MEM32(it);
            // the player family class, its id (vfunc +0x40, sub_E8860: [ecx+8]) and its flags object
            if (family && X86_MEM32(family) == region::kPlayerFamilyVtable && X86_MEM32(family + 0x8u) == id &&
                X86_MEM32(family + 0x18FCu) == region::kFamilyFlagsVtable)
                flags = family + 0x18FCu;
        }
        if (!flags) {
            static bool warned = false;
            if (player == 0 && !warned) {
                warned = true;
                LOGW("districts: player 1 family %u has no progression flags, nothing unlocked", id);
            }
            continue;
        }
        const uint16_t goals = X86_MEM16(flags + 0x4u), places = X86_MEM16(flags + 0x28u);  // words 0, 18
        if ((goals & kDistricts) == kDistricts && (places & kDistricts) == kDistricts) continue;
        X86_MEM16(flags + 0x4u) = uint16_t(goals | kDistricts);
        X86_MEM16(flags + 0x28u) = uint16_t(places | kDistricts);
        LOGI("districts: URBZ_UNLOCK_DISTRICTS opened locations 1-9 for player %u (family %u): goal word 0 "
             "%04X -> %04X, location word 18 %04X -> %04X",
             player + 1, id, unsigned(goals), unsigned(goals | kDistricts), unsigned(places),
             unsigned(places | kDistricts));
    }
}

// Which lot is loaded, so a run can prove where it ended up: the load state stores [0x35AB28] - 1
// at [[0x3586FC] + 0x24] (sub_9C300 case 2), and sub_9E8A0 indexes the cam_intro name table at
// 0x2E1C34 with it (2 = cam_intro_diamond_heights).
void LogLot(uint8_t* base) {
    static uint32_t last = ~0u;
    const uint32_t lots = X86_MEM32(region::kLots);
    if (!lots) return;
    const uint32_t lot = X86_MEM32(lots + 0x24u);
    if (lot == last || lot >= 12u) return;
    last = lot;
    const uint32_t name = X86_MEM32(region::kCamIntroNames + 4u * lot);
    LOGI("districts: in lot %u (%s)", lot + 1, name ? reinterpret_cast<const char*>(base + name) : "?");
}
}  // namespace

X86_FUNC(URBZ_ORIGINAL(URBZ_FN_PLAY_UPDATE));
X86_FUNC(URBZ_FN_PLAY_UPDATE) {
    static const bool unlock = [] {
        const char* s = std::getenv("URBZ_UNLOCK_DISTRICTS");
        const bool on = s && s[0] && std::strcmp(s, "0") != 0;
        if (on) LOGI("districts: URBZ_UNLOCK_DISTRICTS set, opening the nine districts on the subway");
        return on;
    }();
    if (unlock) {
        UnlockDistricts(base);
        LogLot(base);
    }
    URBZ_ORIGINAL(URBZ_FN_PLAY_UPDATE)(ctx, base);
}
