// Every guest address the host code reads, writes, calls or hooks, for both releases the port builds
// from: the USA disc (default.xbe SHA-1 5712b6a3..., config/game.toml) and the European one
// (En,Fr,De,Es,It,Nl,Sv; SHA-1 ef9f7455..., config/game-eu.toml). CMakeLists.txt picks the release
// and defines URBZ_REGION_USA or URBZ_REGION_EU for the whole executable.
//
// The two XBEs are the same code base, but the European one carries the localisation and is 8 KB
// larger, so everything moved, by different amounts in different places: in this table code by
// +0xD0 to +0x1D50, .data and .bss by +0x16B0 to +0x16C0, the .rdata vtables by +0x1808. Each
// European address below was found from the behaviour the USA comments describe (the instructions,
// constants, struct offsets, callers and callees) and then re-derived by an independent check; none
// is a guessed delta. The comments in hooks.cpp, cheats.cpp and hud_state.cpp keep naming the USA
// addresses: this table translates them.
//
// Hooks replace a recompiled function by its name, sub_<address>, so an address that is wrong for a
// release does not always fail loudly. Some USA function addresses (0x1F0E0, 0x25290) are entries of
// unrelated functions in the European image, and a hook left on the USA name would silently replace
// one of those; the others fall inside European functions, where a hook on the USA name defines a
// function nothing calls and never runs (it fails to link only if it calls its __imp__ original).
// Everything address-dependent goes through here.
//
// Struct offsets, vtable slots, argument layouts, cheat rows and the front-end flow numbers were
// checked and are the same in both releases. One behavioural difference: the European engine's frame
// tick is 1/50 s where the USA one's is 1/60 s (see kFrameStepCeilingTicks).
#pragma once

#include <cstdint>

#if !defined(URBZ_REGION_USA) && !defined(URBZ_REGION_EU)
#error "URBZ_REGION_USA or URBZ_REGION_EU must be defined (CMakeLists.txt does it)"
#endif

// The recompiled original of a hooked function: URBZ_ORIGINAL(URBZ_FN_FRAME_STEP) is
// __imp__sub_0018E360 in the USA build and __imp__sub_0018F8A0 in the European one.
#define URBZ_CAT_(a, b) a##b
#define URBZ_CAT(a, b) URBZ_CAT_(a, b)
#define URBZ_ORIGINAL(fn) URBZ_CAT(__imp__, fn)

#if defined(URBZ_REGION_USA)

// hooked functions                                     what it is (hooks.cpp, cheats.cpp, hud_state.cpp)
#define URBZ_FN_FRAME_STEP        sub_0018E360  // the frame step, stdcall(float elapsed), ret 4
#define URBZ_FN_CAMERA_ZOOM       sub_0001FC20  // camera zoom, camera in eax
#define URBZ_FN_PAD_REPEAT        sub_0018D6D0  // button auto-repeat, pad in eax
#define URBZ_FN_MENU_REPEAT_GATE  sub_0001D530  // menu held-repeat gate, (pad, direction), ret 8
#define URBZ_FN_CAMERA_IDLE       sub_0001F0E0  // camera idle auto-return, camera in esi, ret 4
#define URBZ_FN_BINDING_EXECUTOR  sub_00173300  // script binding executor, (group), ret 4
#define URBZ_FN_CAMERA_SHOT       sub_0001F320  // shot-mode camera glide, camera in eax
#define URBZ_FN_PLAY_UPDATE       sub_000988B0  // per-frame update of the play states
#define URBZ_FN_APP_FRAME         sub_00011E00  // the application's per-frame update
#define URBZ_FN_HUD_GETTER        sub_001416C0  // the HUD movie's variable getter, HUDData in ecx
#define URBZ_FN_MOTIVE_REFRESH    sub_00142430  // refreshes one motive bar's cache (called, not hooked)
#define URBZ_FN_APT_WALK          sub_00229760  // the Apt display-list walk

namespace region {
constexpr const char* kName = "USA";
// called through hle::Call
constexpr uint32_t kEnterCheatCode = 0x0004A280u;  // eax = options, ecx = row
// the frame step
constexpr uint32_t kTickSeconds = 0x002F024Cu;     // float, seconds per engine tick (1/60)
constexpr uint32_t kTickCount = 0x002E2A7Cu;       // int, ticks this frame
constexpr uint32_t kTickTotal = 0x00358898u;       // uint, running tick total
// the menu repeat gate's frame delta, read only by that function
constexpr uint32_t kMenuDelta = 0x00358494u;
// camera rates
constexpr uint32_t kIdleZoomAccel = 0x002E4D9Cu;   // float 0.05
constexpr uint32_t kIdleYawAccel = 0x002E4D98u;    // float, the dead auto-yaw twin
constexpr uint32_t kShotStep = 0x002E4DA4u;        // float 0.6
// pads: the four pad objects the binding executor reads
constexpr uint32_t kPads = 0x002F027Cu;
// districts
constexpr uint32_t kNeighborhood = 0x002EDF48u;
constexpr uint32_t kPlayerIds = 0x0035AB10u;       // player 1, player 2 at +4
constexpr uint32_t kPlayerFamilyVtable = 0x002C5A88u;
constexpr uint32_t kFamilyFlagsVtable = 0x002C34D0u;
constexpr uint32_t kLots = 0x003586FCu;
constexpr uint32_t kCamIntroNames = 0x002E1C34u;   // 12 pointers to cam_intro_* names
// cheats and the front end
constexpr uint32_t kOptions = 0x0035A868u;
constexpr uint32_t kSystems = 0x002EDD18u;
constexpr uint32_t kLotGlobals = 0x002EDF60u;
// the HUD
constexpr uint32_t kHudDataPtr = 0x0035A740u;
// The engine's own ceiling on one frame step: 15 ticks of 1/60 s. The host keeps it, in its own
// 1 ms ticks.
constexpr int kFrameStepCeilingTicks = 250;
}  // namespace region

#else  // URBZ_REGION_EU

#define URBZ_FN_FRAME_STEP        sub_0018F8A0  // USA 0x18E360
#define URBZ_FN_CAMERA_ZOOM       sub_0001FD20  // USA 0x1FC20
#define URBZ_FN_PAD_REPEAT        sub_0018EC20  // USA 0x18D6D0
#define URBZ_FN_MENU_REPEAT_GATE  sub_0001D620  // USA 0x1D530
#define URBZ_FN_CAMERA_IDLE       sub_0001F1E0  // USA 0x1F0E0
#define URBZ_FN_BINDING_EXECUTOR  sub_001744F0  // USA 0x173300
#define URBZ_FN_CAMERA_SHOT       sub_0001F420  // USA 0x1F320
#define URBZ_FN_PLAY_UPDATE       sub_000999F0  // USA 0x988B0
#define URBZ_FN_APP_FRAME         sub_00011EF0  // USA 0x11E00
#define URBZ_FN_HUD_GETTER        sub_001426F0  // USA 0x1416C0
#define URBZ_FN_MOTIVE_REFRESH    sub_00143460  // USA 0x142430
#define URBZ_FN_APT_WALK          sub_0022AC00  // USA 0x229760
// European only (language.cpp): the boot language screen's update, vtable 0x2C3964 slot 1, thiscall
#define URBZ_FN_LANGUAGE_UPDATE   sub_00058180

namespace region {
constexpr const char* kName = "Europe";
constexpr uint32_t kEnterCheatCode = 0x0004A350u;  // USA 0x4A280
constexpr uint32_t kTickSeconds = 0x002F190Cu;     // USA 0x2F024C; 0.02 here, not 1/60
constexpr uint32_t kTickCount = 0x002E412Cu;       // USA 0x2E2A7C
constexpr uint32_t kTickTotal = 0x00359F58u;       // USA 0x358898
constexpr uint32_t kMenuDelta = 0x00359B54u;       // USA 0x358494
constexpr uint32_t kIdleZoomAccel = 0x002E644Cu;   // USA 0x2E4D9C
constexpr uint32_t kIdleYawAccel = 0x002E6448u;    // USA 0x2E4D98
constexpr uint32_t kShotStep = 0x002E6454u;        // USA 0x2E4DA4
constexpr uint32_t kPads = 0x002F193Cu;            // USA 0x2F027C
constexpr uint32_t kNeighborhood = 0x002EF608u;    // USA 0x2EDF48
constexpr uint32_t kPlayerIds = 0x0035C1D0u;       // USA 0x35AB10
constexpr uint32_t kPlayerFamilyVtable = 0x002C7290u;  // USA 0x2C5A88
constexpr uint32_t kFamilyFlagsVtable = 0x002C4CD8u;   // USA 0x2C34D0
constexpr uint32_t kLots = 0x00359DBCu;            // USA 0x3586FC
constexpr uint32_t kCamIntroNames = 0x002E32E4u;   // USA 0x2E1C34
constexpr uint32_t kOptions = 0x0035BF28u;         // USA 0x35A868
constexpr uint32_t kSystems = 0x002EF3D8u;         // USA 0x2EDD18
constexpr uint32_t kLotGlobals = 0x002EF620u;      // USA 0x2EDF60
constexpr uint32_t kHudDataPtr = 0x0035BE00u;      // USA 0x35A740
// The European engine ticks in 1/50 s (its clock init stores 0.02 into kTickSeconds), so its own
// ceiling of 15 ticks is 0.3 s, not the USA build's 0.25 s.
constexpr int kFrameStepCeilingTicks = 300;
// The boot language screen (European only, language.cpp). Its selector takes eax = row, ecx = the
// screen; it sets the text language, reloads the string tables and marks the screen done at +0x80,
// the byte the update tests first.
constexpr uint32_t kLanguageSelect = 0x000580F0u;
constexpr uint32_t kLanguageScreenDone = 0x80u;
constexpr uint32_t kTextLanguage = 0x0036D604u;  // the game's language number the selector wrote
}  // namespace region

#endif
