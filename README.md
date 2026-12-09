# The Urbz: Sims in the City - Static Recompilation

An unofficial native PC port of the original Xbox release of *The Urbz: Sims in the City* (USA, and
the European release with all of its seven languages - see **The European release** below),
produced by statically recompiling the game's x86 XBE with the
[XboxXBERecomp SDK](https://github.com/TGP482/XboxXBERecomp) (vendored in `sdk/`). It builds for
**Windows** (Direct3D 12 + XAudio2) and for **Linux** (Vulkan + SDL3), from the same recompiled
code.

This repository contains **no game code and no game assets**. It holds tooling, configuration and
host-side glue only. You must supply your own legally acquired copy of the disc.

## Run it on Windows

You supply the game: the USA Xbox release, as a disc image or as the files from one. For the
European disc take the `-EU` download instead (`Urbz-EU.zip`, `Urbz-EU-linux-x64.tar.zst`) where a
release offers one, or build it from source; everything else below is the same.

1. Download `Urbz.zip` from [Releases](https://github.com/abilliontokens/urbz-recomp/releases/latest)
   and unzip it anywhere.
2. Put your disc image in the `assets` folder beside `Urbz.exe`, so you have
   `Urbz.exe` and `assets\<anything>.iso`. A whole-disc dump or a plain xiso both work, and so do
   extracted files (`default.xbe` with its `DATA` and `movies` folders beside it).
3. Run `Urbz.exe`. It mounts the image as the console's `D:` and boots the game.

You need Windows 10/11 x64 and a Direct3D 12 GPU. Play it with a controller (Xbox, PlayStation and
Switch pads all work, through SDL) or with the keyboard and mouse - see **Controls** below. The first
run writes `settings.toml`, `logs\` and `hdd\` (where saves go) beside the exe. In game, **F1** opens
settings (display mode, resolution, aspect ratio, ultrawide, vsync, frame cap, HDR, render scale,
anisotropic filtering, the modern HUD) and the game's own console cheats, which are off until ticked
and never saved, and **F2** the frame-time graph.

## Run it on Linux

Same deal: you supply the game.

1. Download `Urbz-linux-x64.tar.zst` from
   [Releases](https://github.com/abilliontokens/urbz-recomp/releases/latest) and unpack it
   (`tar --zstd -xf Urbz-linux-x64.tar.zst`).
2. Put your disc image in the `assets` folder beside `Urbz`, exactly as on Windows.
3. Run `./Urbz`.

You need an x86-64 machine with a Vulkan 1.3 driver and the Vulkan loader (`vulkan-icd-loader`,
`libvulkan1`); glslang travels in `lib/` beside the binary, SDL3 and Dear ImGui are linked in.
Wayland and X11 both work - the window goes through SDL3. F1 and F2 are the same panels as on
Windows, with one honest difference: **HDR is Windows-only**, and the F1 panel says so rather than
offering a switch that does nothing. Everything else - display mode, resolution, aspect ratio,
ultrawide, vsync, frame cap, render scale, anisotropic filtering, the modern HUD, the cheats - is
the same, and `settings.toml`, `logs/`, `hdd/` and `shadercache/` land beside the binary as usual.

HDR is a Windows-only path. It is off by default, and off the picture is exactly what it always was. Auto uses HDR when the
display the window is on has it turned on in Windows, and On asks for it whatever the display reports;
the panel says underneath whether HDR is really on and, if not, why. Paper white is how bright the
game's white is drawn, 100-400 nits. Peak brightness is the most any highlight may reach, and left at
its default it takes the display's own maximum. The game itself is drawn in 8-bit SDR, so HDR does not
add detail: it puts that picture on an HDR display at a sensible brightness instead of washed out.

Any frame rate runs the game at its real speed, including uncapped on a high-refresh display. The
engine quantised its frame step to whole 60ths of a second, which made it run 2.4x fast at 144 fps;
the host replaces that quantiser with the time that really passed (`src/game/hooks.cpp`, measured at
1.000 game seconds per real second at 60, 144 and unlimited).

The city districts hold 60 fps at every camera distance, where they used to fall to 43 fps zoomed
out; uncapped, the same scenes run 183-278 fps. The engine has no level of detail and submits every
visible object as its own draw call, so zooming out simply submits more - the host side of that was
made cheap rather than the view restricted. First entry into a district no longer stalls on shader
compilation: compiles run on worker threads and are cached in `shadercache\` beside the exe, so a
district that cost 452 ms in a single frame now costs none once that cache is warm. The measured
before/after, the 2x2 against the compiler flag and the verification are in `docs/status.md`.

Diagnostics: `XBE_PERF=1` logs frame timing, `XBE_CAPTURE_DIR=<folder>` enables the F3 frame
capture (its `frame.txt` also lists each texture it dumps as `tex_<address>.bmp` as guest memory
held it: how many of its levels are all zero and how it begins, so a black dump tells a texture the
game left zero from one decoded wrong), `XBE_CAPTURE_PROBE=<x>,<y>` (fractions of the picture, e.g.
`0.85,0.45`) makes that capture name every clear and draw that changed the pixel there or reached
it, `XBE_D3D12_DEBUG=1` the Direct3D 12 debug layer (Windows), and `XBE_BIND_SCALE`/`XBE_BIND_LOG`
tune and trace the input binding scale. `XBE_MUTE=1` starts the game with audio silenced.
`XBE_STATE_VERIFY=1` logs any draw state that changed without being marked for the render thread,
and `XBE_NO_STATE_DIRTY=1` compares all of it on every draw instead of the marked part. The
`URBZ_*` environment variables (`URBZ_NO_STEP`, `URBZ_NO_ZOOM`, `URBZ_NO_REPEAT`, `URBZ_NO_UIGATE`,
`URBZ_NO_IDLECAM`, `URBZ_NO_BINDINGS`, `URBZ_NO_SHOTCAM`, `URBZ_AUTOSTART`, `URBZ_STEP`, set in
`src/game/hooks.cpp` and `src/common/game_info.cpp`) disable individual frame-rate and input fixes
for testing.

If it says the game is missing, the `assets` folder has no image or extracted `default.xbe` in it.
The exe only runs the XBE it was recompiled from - SHA-1 `5712b6a3...` for the USA build,
`ef9f7455...` for the European one; any other build (the other region's disc included) is offered as
a warning you have to confirm, and will not run properly if you take it.

## The European release

*The Urbz* (Europe) (En,Fr,De,Es,It,Nl,Sv) is the same game with its text and the EA logo movie in
seven languages (its intro, attract and ending movies are single PAL versions). Its XBE is a
separate build, 8 KB larger, so every address the host code touches moved; `src/game/region.h` holds
both releases' addresses, each European one found from what the USA code does and checked
independently, and `config/game-eu.toml` is its recompiler config. `CMakeLists.txt` tells the two
discs apart by the SHA-1 of `assets/default.xbe` and builds the matching one (`-DURBZ_REGION=USA` or
`EU` forces it); an executable runs one release, not both.

The game asks for its language itself, on a screen before the EA logo, at every start. The F1 panel
(and `language` in `settings.toml`: `ask`, `en`, `fr`, `de`, `es`, `it`, `nl` or `sv`) can answer
that screen for you; the default, `ask`, leaves it to you. The choice shows from the next start,
because the game loads its text only when the language is picked. The European engine ticks in 50ths
of a second where the USA one ticks in 60ths; the frame step hook turns both into real time, so the
European game runs at the same speed as the USA one at any frame rate instead of 1.2x fast at 60
fps. It still plays its PAL movies (`*_pal.xmv`). They are 640x480 where the USA ones are 640x448,
but the game draws them through a scissor rectangle of rows 16 to 463, the rows the host presents,
so nothing it shows is cut (captured on the intro; the attract movie covers the same rows). Only the
EA logo is drawn over all 480 rows, and the 16 rows left out at the top and the bottom hold nothing
but its background, as on the USA disc.

## Controls

The game itself only ever reads an Xbox pad, so keyboard and mouse are translated into one on port 0
(`src/common/input_kbm.cpp`). A controller and the keyboard can be used at the same time; neither
takes input away from the other. Up to four controllers are picked up in the order they are plugged
in, and the keyboard is always port 1.

| Keyboard / mouse | Pad | In game |
| --- | --- | --- |
| `W` `A` `S` `D` | left stick | walk; menus that read the stick |
| arrow keys | D-pad | menu and dialog navigation |
| mouse, right button held | right stick | camera, deflected from where you pressed: rotate and zoom |
| `Q` / `E` | right stick left/right | rotate the camera |
| `R` / `F` | right stick up/down | zoom the camera in / out |
| mouse wheel | right stick up/down, in pulses | zoom the camera in / out |
| space | A | accept, interact |
| escape, backspace | B | cancel, back |
| `X` / `Y` | X / Y | |
| `Z` / `C` | left / right trigger | |
| `1` / `2` | black / white | |
| enter | Start | "press Start", pause menu |
| tab | Back | |
| shift / ctrl, middle mouse | left / right stick click | |

The camera is the right stick and nothing else: the game turns on its X axis and zooms on its Y,
which is also what moves its height and field of view - there is no separate tilt. Rotation
direction follows the game's own invert-camera-rotation option.

Keys are read only while the game window has focus, and are dropped when it loses focus, so an
alt-tabbed game does not walk on by itself. While the F1 settings panel is up it owns the keyboard
and the mouse and the game sees neither.

## Status

| Stage | State |
| --- | --- |
| Disc image read and extracted (`tools/xiso_extract.py`) | done - 44 files, see `docs/iso-extract.md` |
| XBE identified and analysed (`tools/xbe_info.py`) | done - see `docs/xbe-analysis.md` |
| XDK build matched against the SDK's signature set | done - XDK 5849, supported by `sdk/xdk/5849` |
| Toolchain (clang 23.1.3 + ninja + cmake) | done - see `docs/toolchain.md` |
| Repo scaffolded from the SDK template | done |
| `config/game.toml` written by `xbe_symbols` | done - 130 of 238 XDK functions located |
| Recompilation and native build | done - 15,942 functions, `Urbz.exe` boots and opens its window, see `docs/status.md` |
| Kernel import coverage (`tools/kernel_coverage.py`) | 123 of 124 covered, see `docs/kernel-coverage.md` |
| Remaining console-surface gaps | see `docs/gap-analysis.md` |

## The game

| Field | Value |
| --- | --- |
| Title ID | `0x45410060` (EA, serial 96) |
| Region | North America (`config/game.toml`); Europe (`config/game-eu.toml`) |
| XBE | `default.xbe`, 3,035,136 bytes, SHA-1 `5712b6a3e2eaaacfcae228cf6154ade499a0033c` (USA) |
| XBE (Europe) | `default.xbe`, 3,043,328 bytes, SHA-1 `ef9f7455a0858f73dd7fd50f73d19d8970d9d950`, entry `0x1F2350` |
| Linked | 2004-10-07 |
| XDK | 1.0.5849 (XAPILIB, XBOXKRNL, LIBCMT, D3D8, XGRAPHC, DSOUND, XMV) |
| Kernel imports | 124 ordinals |

Each build is pinned to one of these two exact XBEs. Another region or revision needs its own
analysis pass (its addresses in `src/game/region.h` and its own config).

## Layout

```
assets/        your disc image and/or the files extracted from it (never committed)
config/        game.toml (USA) and game-eu.toml (Europe) - recompiler configs written by xbe_symbols,
               then hand-corrected
docs/          analysis and bring-up notes
sdk/           XboxXBERecomp SDK checkout (recompiler, runtime, XDK HLE, D3D12 and Vulkan renderers)
src/common/    host-side code: game_info.cpp defines app::kGame, input_kbm.cpp the keyboard pad
src/game/      hooks and overrides for recompiled functions (src/game is excluded from the host glob)
tools/         xiso_extract.py (XDVDFS reader), xbe_info.py (XBE reader), env.bat (toolchain PATH)
cmake/         windows-cross.cmake - clang-cl/lld-link toolchain for cross-building the exe on Linux
generated/     recompiler output (never committed)
```

`build.bat` / `release.bat` build and package on Windows; `build.sh` / `release.sh` do the same on
Linux, and `release.sh` also picks up a cross-built `Urbz.exe` when one is there.

## Build it from source

1. Put your disc image in the repository root, or `default.xbe` plus its `DATA` and `movies`
   folders in `assets/`.
2. Extract it:
   ```
   python tools/xiso_extract.py info    "<your>.iso"
   python tools/xiso_extract.py extract "<your>.iso" assets
   ```
3. Check that the XBE is the one this configuration targets:
   ```
   python tools/xbe_info.py assets/default.xbe --json build/xbe_info.json --markdown docs/xbe-analysis.md
   ```
   The SHA-1 must match the table above.
4. Install the toolchain and build.

   Windows:
   ```
   tools\env.bat
   build.bat
   ```
   `build.bat` configures the `release` preset, which tells from `assets/default.xbe` whether this
   is the USA or the European release, builds `xbe_symbols`, writes that release's config
   (`config/game.toml` or `config/game-eu.toml`, both already in the repository) only if it is
   missing, then recompiles the XBE and builds `Urbz.exe` into `out/build/release`.

   Linux (clang, cmake, ninja, the Vulkan headers and loader, glslang, zlib):
   ```
   ./build.sh
   ```
   Same three steps against the `linux-release` preset, into `out/build/linux-release/Urbz`.

   The first build is long either way: it compiles one C++ function per guest function. The
   recompiler's output is platform-neutral, so `generated/` is shared between the two targets.

5. Package a release with `release.bat` (Windows) or `./release.sh` (Linux).

   The Windows exe can also be cross-built from Linux, which is how the released one is made:
   install [xwin](https://github.com/Jake-Shadle/xwin) and splat an MSVC/Windows SDK cache, then
   ```
   cmake --preset host-tools    && cmake --build --preset host-tools
   cmake --preset windows-cross && cmake --build --preset windows-cross
   ```
   `host-tools` builds `xbe_recomp` for this machine (the cross build runs it rather than building
   it for Windows); the exe lands in `out/build/windows-cross/Urbz.exe` and `./release.sh` zips it.

## Working on the port

- Never edit anything in `generated/`; it is rewritten on every recompile.
- Behaviour changes go in `src/game/` as `X86_FUNC(sub_XXXXXXXX)` overrides (call
  `__imp__sub_XXXXXXXX` for the original) or as `[[hook]]` entries in `config/game.toml`. A function
  or global the host uses gets both releases' addresses in `src/game/region.h` and is named through
  it (`X86_FUNC(URBZ_FN_...)`, `URBZ_ORIGINAL(...)`, `region::k...`), never by a bare address: a USA
  address is either some other function's entry in the European image, and a hook on it would
  replace that function without any error, or the middle of one, and the hook would never run.
- Analysis mistakes are corrected in `config/game.toml` with `[[function]]`, `[[switch]]` and
  `[xbe] data_ranges`.
- `python sdk/tools/symbols/xbe2pe.py config/game.toml game.exe` writes a flat PE with the
  recompiled functions as exports, for symbol work in Ghidra.

## Legal

Bring your own disc. Do not commit or distribute the XBE, the disc image, extracted assets, or
any key material. `assets/`, `generated/`, `*.iso` and `out/` are ignored by git for that reason.
The SDK is MIT licensed; see `sdk/LICENSE` and `sdk/THIRD_PARTY.txt`.
