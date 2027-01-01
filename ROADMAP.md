# Roadmap

Where this port is going, and in what order. [AGENTS.md](AGENTS.md) covers how
to work in the repo. Tick items as they land and add work as it turns up. Keep
the evidence for finished items in [HANDOFF.md](HANDOFF.md). Facts from outside
the repo cite their source; [Prior art and references](#prior-art-and-references)
lists them.

## Goals

The aim is the ultimate version of Battlefront II: the Xbox version's split
screen and content, the PC version's mods and controls, and Battlefront
(2004)'s maps, running natively on modern PCs. Four goals get there:

1. **Both Battlefronts.** Run the Xbox *Star Wars: Battlefront II* (2005) and
   *Star Wars: Battlefront* (2004) on one runtime, with all of their maps, and
   make BF1's maps playable in BF2.
2. **Every PC mod.** Anything the PC version of BF2 can load: addon maps, sides,
   shell and UI replacements, script and game-mode mods, community patches.
3. **Split screen anywhere.** Every mode and every map, up to four players,
   including networked matches.
4. **Native code, then no XBE.** Replace lifted Xbox code with native code one
   subsystem at a time, until the port needs only the game's maps and assets.

## Where it stands (2026-12-29)

**Works** (upstream evidence in [HANDOFF.md](HANDOFF.md) and the
[port log](docs/history/port-log.md)):

- Boot to the menus, offline matches through to the awards screen, profile saves.
- System Link LAN and Direct IP (`-connect`).
- Renderers: D3D11 on Windows; OpenGL 4.3 on Linux, with a CPU fallback.
- Display: true widescreen at any aspect, internal resolution up to 8×. The
  renderer fixtures pass; HANDOFF.md records no in-game run yet.
- Input and UI: mouse and keyboard, and the F1 overlay.

**Doesn't yet:**

- **Upstream fixes.** `master` lacks upstream v0.1.4.
- **Reproducibility.** The lifted code can't be regenerated from the repo.
- **Split screen.** The guest now gets a pad per host controller, but nobody
  has played split screen in this port yet (Track E).
- **Content.** PC `.lvl` files don't load, and no addon has been shown to load.
- **Battlefront (2004).** Not supported.
- **Releases.** The Windows updater still pulls upstream's releases.
- **Testing.** There is no CI.

**Architecture today:**

- The lifted code is 21,006 functions.
- Graphics, sound and input run as lifted XDK code over emulated NV2A, MCPX APU
  and USB hardware.
- The kernel and the network stack are native.
- `default.xbe` is still loaded at runtime.

## Upstream

[sageajnz-create/BF2classicRecomp](https://github.com/sageajnz-create/BF2classicRecomp)
is actively maintained (v0.1.4 came out on 2026-12-29). Its aim is a faithful
recompilation of the Xbox game. This fork builds on it rather than competing
with it.

- **Take.** Merge every upstream release into `master`. Upstream's releases so
  far have brought performance work, rendering fixes, PC controls and the
  launcher, and the fork gets all of it for the cost of a merge.
- **Give.** Offer upstream the fixes that fit its aim: bugs, builds, platform
  support. Candidates today:
  - **PR #2** (the disc-setup GUI, still open) never adds `game_setup.c` to the
    Makefile, so the Makefile build fails to link (reproduced 2026-12-29). Add
    the one-line Makefile fix to `xiso_file_picker`.
  - **The `apu_vp` test** stopped linking after `121f044`, upstream too. The
    fix gives the test the stand-in it lacks.
  - **The true widescreen work** (`10bc1bb`), if you want it upstream as well.
- **Keep apart.** Fork features live in new files and behind settings
  (AGENTS.md rule 10), so merges stay cheap.
- **Expect divergence later.** Once Track B replaces a subsystem that upstream
  still works on, upstream's changes there stop applying. Port those by hand,
  and keep merging everything else.
- **Coordinate where work overlaps.** Upstream works on controls and display
  too (mouse and key bindings in v0.1.4, HD scaling in v0.1.2). Check what it
  is doing before starting in those areas.

## Principles

- **The game stays playable.** Every merge to `master` boots, plays a match to
  the awards screen and saves.
- **Replace at boundaries, with a way back.** A native replacement sits behind a
  switch until it has matched the lifted code and survived play.
- **Stay mergeable with upstream.** Fork features go in new files and behind
  settings, so every upstream release merges cheaply (see [Upstream](#upstream)).
- **Name before you change.** Mods, split screen and native code all start from
  knowing what a function does, so Track A comes first and never really stops.
- **The runtime is title-agnostic.** Guest addresses and quirks live in
  `bf2_recomp/` (later also `bf1_recomp/`), not in `tools/xboxrecomp/src/`.
- **Players supply the game.** No game data or keys go in the repo, and players
  install their own mods.
- **Respect licenses.** Check a project's license before taking code from it.
  Several community projects are GPL, AGPL or unlicensed (see
  [Prior art](#prior-art-and-references)).

## Order of work

| Milestone | Items | Needs |
| --- | --- | --- |
| M0 Set up the fork | Phase 0 | |
| M1 Know the binary | A1, A2, A3 | M0 |
| M2 Local multiplayer | E1, E2, native input (B1) | E1's first step works today |
| M3 Xbox addons and a mod file system | D1, D2, native files (B1) | M1 |
| M4 Native Lua | B2 (Lua), A4 | M1 |
| M5 PC mods | D3, D4, D5 | M3, M4 |
| M6 Split screen everywhere | E3, E4, E5 | M2, M4 |
| M7 Battlefront (2004) | Track C | M0; C2 before C3 |
| M8 Native engine, no XBE | B2 (rest), B3, B4 | Everything above |

M2 is the quickest visible win: the console's split screen is already in the
lifted code. M1 pays for everything after it.

## Phase 0: Set up the fork

- [ ] **Take upstream v0.1.4.** Merge `xiso_file_picker` into `master`: it holds
  v0.1.4 plus the Linux build fix `189af63`.
  - A trial merge (`git merge-tree`, 2026-12-29) conflicts in eight files, all
    between the widescreen commit `10bc1bb` and v0.1.4:
    - `bf2_recomp/CMakeLists.txt`
    - `src/gpu_world.c`, `src/main.c`, `src/overlay_config.c`, `src/overlay_menu.c`
    - `tests/check_overlay_config.c`
    - `tests/gpu_world/CMakeLists.txt` and `tests/gpu_world/check.c`
  - The other files merge cleanly as text. Only the checks show whether they
    still work together.
  - Add the three v0.1.4 patches to the AGENTS.md ledger.
  - Rerun every check, then play with mouse look on at a non-16:9 aspect.
  - After that, merge each upstream release the same way.
- [ ] **Offer fixes upstream.** The candidates are listed under
  [Upstream](#upstream).
- [ ] **Licensing.**
  - What's licensed today:
    - The root has no LICENSE, so `bf2_recomp/`, `launcher/` and the root
      `tools/` carry no grant from their upstream authors.
    - Only `tools/xboxrecomp/` is licensed: MIT, except the APU and NV2A files
      taken from xemu, which are LGPL-2.1-or-later and listed in its `NOTICE`.
  - To do:
    - Ask upstream to add a license. It is active, and one license would cover
      both projects.
    - Choose a license for this fork's own work.
    - Keep the LGPL text and notices in every release.
- [ ] **Releases under the fork's name.**
  - Retarget or turn off the Windows auto-updater (`GITHUB_REPO` in
    `tools/windows_setup.py`), and the upstream link in
    `docs/WINDOWS_QUICKSTART.md`. Upstream ships often, so an unchanged Windows
    build of the fork would update itself to upstream's next release.
  - Choose a version line for fork releases.
  - Pick a name for the fork and use it in the README, window title, icon and
    release files, so its builds aren't mistaken for upstream's.
- [ ] **Refresh HANDOFF.md.** It still describes upstream's preview.7 days,
  before v0.1.0 through v0.1.4. Upstream last updated it on 2026-11-30, so the
  fork can take it over without many merge conflicts.
- [ ] **Check the player's XBE.** The lifted code matches one build: the one
  `docs/reference/xbe-analysis.json` describes, built 2006-06-19, image size
  14,038,016 bytes. Nothing checks that the player's `default.xbe` is that
  build, so a different disc revision or a title-update XBE would run the code
  against the wrong data.
  - At startup, compare the certificate, build date and section hashes, and
    name the expected build in the error.
  - Collect reports of the revisions players own, and support each one that
    appears in numbers, through per-build generation (A1) or data patches.
- [ ] **CI on GitHub Actions.**
  - Linux: the CMake build with CTest, `make test` with
    `SDL_VIDEODRIVER=dummy`, and the GL fixtures under Xvfb with Mesa.
  - Windows: an MSVC build with CTest.
  - Cache the generated-code objects.
- [ ] **One source list.** The Makefile had lost `game_setup.c` (fixed
  2026-12-29). Generate one build file's list from the other, or have CI build
  both.
- [ ] **Release builds.**
  - Linux in the Ubuntu 24.04 container (`tools/build_linux_release.sh`), which
    keeps the glibc 2.38 floor.
  - Windows with `tools/build_windows_release.py`.

## Track A: Know the binary

Mods need the level loaders and Lua bindings. Split screen needs the player,
controller and viewport code. Native code needs clean boundaries. Battlefront
(2004) needs the same knowledge for a second binary. All of that starts here.

- [ ] **A1 Reproducible generation.** Recover the generator's inputs and commit
  them as a recipe: seed functions, indirect-call feedback, entry stubs,
  `--split 250` and the other flags. Add a script that runs the pipeline on the
  player's `default.xbe` into a scratch directory and diffs the result against
  `gen/`.
  - This also lets the repo stop carrying lifted code: generate it at build time
    from the player's own XBE.
  - *Done when* regeneration reproduces `gen/` apart from the ledgered patches.
- [ ] **A2 Patches as data.** Move every hand patch into something the
  generator applies.
  - Whole-function replacements use `--manual-functions` or `--exclude-manual`.
  - Statement-level hooks use a small patch format: function, anchor,
    replacement.
  - *Done when* a regenerated build behaves exactly like the current one.
- [ ] **A3 Symbol map.** Check in a table such as `bf2_recomp/symbols/bf2.csv`
  (address, name, kind, confidence, source) and feed it to the generator, so the
  lifted code carries names. Sources, cheapest first:
  - **Lua bindings.**
    - The game registers its C functions with Lua by name. Each name is a
      string in `.rdata`, paired with a function pointer, so a scanner can match
      them up.
    - The Xbox build has 554 `ScriptCB_*` functions: 522 shared with PC and 32
      Xbox-only. Gametoast's per-platform lists give the names to check against
      (GTD `ScriptCB_Functions/XBOX.txt`).
    - Six addresses are already known (see AGENTS.md).
  - **The PC decompilation.**
    - Gametoast/swbf2decomp names the PC (Steam) engine from debug-build PDBs.
    - The console and PC builds share most of the engine, so a matched function
      can take its PC name.
    - That repo has no license: take names and facts from it, never code.
  - **Lua itself.** BF2 uses Lua 5.0.2. Match the VM against that release by its
    error strings and code shape.
  - **XDK libraries.** Classify by section (D3D, DSOUND, XPP, XNET, XONLINE,
    XMV, XGRPH, D3DX), then name with Ghidra function ID. The CRT and math
    helpers work the same way.
  - **RTTI and vtables** through `tools/rtti`, if the build kept RTTI.
  - **Tracing.** Record what runs while a map loads or a menu opens.
  - *Done when* every function in the XDK sections and every Lua binding has a
    name, and the AGENTS.md address table is generated from the map.
- [ ] **A4 Engine notes.** Write one page in `docs/engine/` per subsystem as it
  is mapped:
  - `.lvl` loading and the chunk handlers.
  - The Lua VM and the ScriptCB table.
  - Players, controllers and viewports.
  - Camera and HUD.
  - The network session.
  - Sound banks and streams.

  Pandemic's shell scripts are readable source, so start from them: they
  shipped with the 2006 mod tools and are mirrored in BAD-AL's
  SWBF2_Xbox_mod_effort (XME `ModTools_lua_src/Shell/scripts/`).
- [ ] **A5 Observability.** Log Lua calls (with script and line), file opens and
  `.lvl` chunk loads, so behaviour can be read off a play session. Start from
  `kernel/recomp_trace.c` and the kernel path log.

## Track B: Native code, then no XBE

Work from both ends at once:

- **From the bottom:** stop emulating Xbox hardware by replacing the XDK
  libraries at their APIs.
- **From the top:** replace engine subsystems with native code that reads the
  same assets.

Progress is measured by how many of the 21,006 lifted functions are still
compiled, and which hardware models still run.

Every replacement follows the same steps:

1. Find the boundary and name what's on it (Track A).
2. Write the native version: in `bf2_recomp/src/native/` if it's
   BF2-specific, or in `tools/xboxrecomp/src/` if any title can use it.
3. Route calls to it through an override, a generator exclusion or a ledgered
   patch.
4. Put it behind a `RECOMP_NATIVE_<name>` switch that defaults to the lifted
   code.
5. Check it. Leaf functions go through `tools.conformance`. Anything larger
   needs `tools.diff` traces or recorded A/B sessions.
6. Ship it on by default for one release, then delete the lifted path.

### B1: XDK libraries above the hardware

| Library | Today | Native target | Unlocks |
| --- | --- | --- | --- |
| XNet, WinSock, XOnline | Native (49 entry points) | Extend as split screen online needs (E5) | E5 |
| XPP and XAPI input | Lifted, on the OHCI and gamepad model | The XAPI input calls on host devices | Four pads, hotplug, per-player assignment (E1) |
| XAPI files and content | Lifted, over the native kernel | Calls into a host virtual file system; content listing without signature checks | D1, D2 |
| DSOUND | Lifted, on the MCPX APU model | Native buffers, streams, 3D voices, ADPCM and effects on SDL2 or XAudio2 | Retires the APU emulation |
| XMV | Lifted | A native decoder | One less lifted library |
| CRT and math | Lifted | Host libc and libm | Speed and readable traces |
| D3D8 (LTCG) | Lifted, on the NV2A pushbuffer executor | Stays until B3 | |

LTCG inlined much of D3D8 into the game's own code, so the pushbuffer is the
only clean graphics boundary. That's why D3D8 waits for B3.

### B2: Engine subsystems

- [ ] **Lua.** Replace the lifted VM with Lua 5.0.2 built from source,
  configured like the game's build (number type and any engine changes), and
  bind the game's C functions to it.
  - SWBF2Phoenix already runs the original compiled scripts on its own Lua 5.0
    build, which suggests this is practical.
  - This brings script debugging and readable errors, hooks for split screen
    (E3), and a home for the PC-only script functions (D4).
- [ ] **`.lvl` loading.** A native chunk reader, shared with the PC-format work
  in D3.
- [ ] **The rest, as Track A maps it:** math and containers, memory pools,
  localization (`Locl`) and ODF parsing.

Prior art for the engine side:

- **Reimplementations that read the original assets:**
  - OpenBF: MIT, Rust, BF1 and BF2.
  - Battlefront Eternal: GPL-3.0, Rust, with its own Lua 5.0 VM.
  - SWBF2Phoenix: AGPL-3.0, Unity.
- **Decompilations of the PC executable:**
  - Gametoast/swbf2decomp claims 19,261 of 19,383 functions implemented.
  - It has no license, so it's a reference to read, not code to copy.

### B3: Renderer

Replace the engine's draw submission with a native renderer that takes its
meshes, textures and materials directly, skipping D3D8 and the pushbuffer. Split
screen then escapes the NV2A executor's limits, and visuals can go past what the
console did.

### B4: No XBE

`default.xbe` is loaded at runtime because lifted code reads its data sections.
Once the code that runs is native, whatever it needs from `.data` and `.rdata`
(tables, constants, strings) must be rebuilt in source or read from the assets.
Until then, treat the XBE as one more asset file the player supplies.

- *Done when* the port boots from the disc's `Data/` and `media/` trees
  without `default.xbe`.

This is the long pole. Expect it to take years, and judge each step by what it
delivers on its own.

## Track C: Star Wars: Battlefront (2004)

What's known:

- **Engine and formats.** BF1 runs on the same Zero engine and `.lvl` chunk
  family as BF2. swbf-unmunge, OpenBF and Battlefront Eternal all read both
  games.
- **Scripts.** BF1's scripts are Lua 4.0.1, not BF2's 5.0.2 (GTD
  `LuaPrograms/Readme.md`).
- **Players.** The console version had two-player split screen (Wikipedia).
- **BF1 maps already reach BF2.**
  - Pandemic's own Xbox DLC for BF2 includes BES2.
  - swbf2_tux (MIT) adds about a dozen BF1 maps to BF2 on Xbox.
  - swbf-unmunge converts BF1 output to BF2 formats
    (`-version swbf -outversion swbf_ii`).

Items:

- [ ] **C1 Inspect the XBE.** Run `tools.xbe_parser` on BF1's `default.xbe` and
  commit the analysis beside BF2's. Record:
  - Title ID and XDK version (not found in public sources).
  - Whether it's an LTCG build. If D3D8 isn't LTCG, the toolkit's D3D8 layer
    (`tools/xboxrecomp/src/d3d/`) can work at the API level instead of the
    pushbuffer.
  - Libraries and sections.
- [ ] **C2 One runtime, two titles.** Move BF2-specific code out of
  `tools/xboxrecomp/src/` behind per-title hooks:
  - The key layout in `input/mkb_input.c`.
  - The ADPCM resolver in `apu/apu_core.c`.
  - The quirks in `kernel/nv2a_pb_exec.c`.
  - The hardcoded title ID `0x45410091` in the launch data page
    (`kernel/kernel_bridge.c`).
- [ ] **C3 Lift it.** Run the pipeline, using the A1 recipe as the model, into
  `bf1_recomp/`. It's a sibling of `bf2_recomp/` with its own `gen/`,
  `recomp_manual.c` and `main.c`, and it builds `swbf1_recomp`. Then work
  through the missing indirect-call targets, kernel gaps and GPU differences as
  `tools/xboxrecomp/docs/GETTING_STARTED.md` describes.
- [ ] **C4 Parity with BF2.**
  - Saves, LAN and Direct IP.
  - Split screen.
  - Widescreen and resolution scaling (find BF1's view-ratio globals).
  - Mouse and keyboard, and the overlay.
- [ ] **C5 One front end.** The disc setup and the launcher read the title ID
  and start the right game. Saves stay separate; settings are shared.
- [ ] **C6 BF1 maps in BF2.** Start from existing work: swbf-unmunge's BF1-to-BF2
  conversion and swbf2_tux's Xbox ports. BF1's Lua 4 scripts have to be
  converted to Lua 5. Once PC mods load (D3), the PC community's BF1 map
  conversions work too.

## Track D: Every PC mod

What's known:

- **How PC addons work.**
  - A PC addon is `GameData\addon\<ABC>\addme.script`: a munged `.lvl` holding
    a compiled Lua script.
  - The script adds missions to `sp_missionselect_listbox_contents` and the
    multiplayer list, and eras and modes to `gMapEras` and `gMapModes`.
  - It loads its own files from `..\..\addon\<ABC>\data\_LVL_PC\`, which fails
    on Xbox (XW part 3, XME findings).
- **How Xbox DLC works.**
  - DLC is built with XLAST and lives in
    `TDATA\4c41001a\$c\4c41001a<offering id>\`.
  - The game has about 61 DLC mission slots, of which Pandemic used 23. Its
    addmes call `AddDownloadableContent("BES2", "bes2g_con", 4)`.
  - The game deletes DLC whose files have changed.
  - The title update in `TDATA\4c41001a\$u\` replaces `default.xbe` and four
    core `.lvl` files (XW part 4, XME findings).
- **Console modders re-munge.** They rebuild PC maps for Xbox
  (`/PLATFORM XBOX`) and package them as DLC. No PC `.lvl` is known to load on
  Xbox as it is.
- **Format differences we know of.**
  - **Scripts:** the same Lua 5.0.2 (`luac -s`) on both, in `scr_` chunks.
  - **Sound:**
    - PC and Xbox sound `.lvl` files differ at byte `0x2C` (5 on PC, 4 on Xbox).
    - Xbox samples are Xbox ADPCM or PCM16, while PC samples are PCM16.
    - Streams are Xbox ADPCM on both (XW sound notes).
  - **Textures:** Xbox `tex_` chunks use Xbox format codes (L8, A4R4G4B4,
    R5G6B5, A8R8G8B8, DXT1, DXT3, A8, A8L8, U8V8). Whether the data is swizzled
    is unconfirmed (swbf-unmunge `handle_texture_xbox.cpp`).
  - **Models:** Xbox segments use their own primitive types (quad lists and
    strips, polygons) and pack normals, tangents and weights their own way
    (swbf-unmunge `handle_model.cpp`, `vbuf_reader.cpp`).
  - **Shaders:** PC uses D3D9 fixed function plus vs_1_1/ps_1_1. The Xbox
    format is unknown.
- **Script API.**
  - The Xbox and PC builds share 522 ScriptCB functions.
  - 32 are Xbox-only: Xbox Live, `CheckContent`, `RebootToDownloaderXBE`.
  - 55 are PC-only: mouse and keyboard, video, EAX (GTD ScriptCB lists).

Items:

- [ ] **D1 Xbox addons and DLC.** `T:\$c\<id>` already maps to
  `<game_dir>/addon/<id>`, but nothing in the repo or the port log shows an
  addon loading.
  - Add `kernel_path` tests for the real layout
    (`TDATA\4c41001a\$c\4c41001a<offering id>\`).
  - Find how the game lists and verifies content, and replace that natively so
    unsigned or edited content isn't deleted. Then a plain folder with an
    `addme.script` should appear.
  - *Done when* a community Xbox DLC map shows in the map list and plays.
- [ ] **D2 Mod file system.** Load several mods at once, with a load order,
  merged directories and per-mod enable.
  - This replaces the one-mod `-mod` overlay, and the launcher's mod manager
    drives it.
  - It also aliases PC paths (`data\_LVL_PC\`) to their converted files.
- [ ] **D3 PC `.lvl` files.** A converter comes first, because it can be tested
  without running the game. Native loaders that accept PC chunks (B2) come
  later.
  - Order of work: sound (a header byte, and PCM16 already plays on Xbox), then
    scripts (expected to work unchanged), textures, models, terrain and the
    rest.
  - swbf-unmunge (MIT) is the reference reader.
  - *Done when* a PC community map loads from `addon/` and plays.
- [ ] **D4 PC-only engine features.**
  - Implement or stub the 55 PC-only ScriptCB functions, so PC scripts that
    call them run.
  - Support what community patches such as Zerted's 1.3 patch rely on.
  - Raise memory limits where PC mods need it. The guest has 64 MB, but the
    runtime already has the 128 MB devkit layout
    (`xbox_SetTotalRam(XBOX_DEVKIT_RAM)`). BF2 doesn't use it yet, and whether
    the retail engine makes use of the extra RAM still needs testing.
- [ ] **D5 Launcher support.** Install PC mod archives, convert them, and show
  what's supported.

## Track E: Split screen anywhere

What's known:

- **Only the console version has split screen.** The PC executable lacks the
  code; "You can enable the menus, but that's it" (Teancum, Gametoast, 2014).
  This port runs the console code, so the feature is already in the lifted
  binary.
- **What Pandemic's shell scripts do**, from their console branches (XME
  `ModTools_lua_src/Shell/scripts/`):
  - **Main menu.** The split-screen button is hidden on PC, and dimmed with
    fewer than two controllers. Choosing it sets the connection type to LAN and
    calls `ScriptCB_SetSplitscreen(1)` (`ifs_main.lua`).
  - **Player count.** The profile screen allows four players on Xbox and two
    elsewhere. It launches with `ScriptCB_SetSplitscreen(<ready players>)`
    (`ifs_split_profile.lua`).
  - **System Link** uses that same screen. Xbox Live allows two players
    (`ifs_split2_profile.lua`).
  - **Offline split screen** covers Instant Action, the Rise of the Empire
    campaign and Galactic Conquest. Galactic Conquest uses one view on the
    strategy map and splits again for battles. Training is hidden.
  - **Script API:**
    - `ScriptCB_SetSplitscreen`, `IsSplitscreen`, `WasSplitscreen`
    - `GetNumCameras`, `GetPausingViewport`, `SetIFScreenViewport`
    - `SetHorizontalSplitScreen`, `IsHorizontalSplitScreen`
    - `GetNumControllers`, `GetPrimaryController`, `UnbindController`
- **In this port:**
  - The viewport count is at `0x004AAB58`. `sub_0004E640` sets it, clamped to
    1–4; it is probably `ScriptCB_SetSplitscreen`.
  - The runtime plugs in one guest pad per host controller (up to four,
    `RECOMP_USB_PADS=auto`, the default), including controllers connected
    later. With one controller the split button stays dimmed. Before this the
    guest always got one pad; `RECOMP_USB_PADS=1` brings that back.
  - Keyboard and mouse always belong to player 1.

Items:

- [ ] **E1 Four local players.**
  - **Done, untested in game:** a guest pad for each host controller, hot
    plug-in included (`usb_gamepad_host_pads()`, polled by the `ohci.c`
    thread). Next, record what the menus and a four-player match do.
  - Unplugging isn't modelled: a guest pad whose host controller goes away
    stays plugged and reports nothing pressed.
  - Assign controllers and keyboard/mouse to players from the overlay and the
    INI.
  - Support unplugging while the game runs.
  - Native input (B1) makes this simpler, but it can be built on the OHCI model.
- [ ] **E2 The console's split screen, done right.** Play every stock split
  mode and fix what breaks. Known risks:
  - The GPU path rejects render targets with a non-zero clip origin and falls
    back to the CPU rasterizer (the `clip_x || clip_y` test in
    `nv2a_pb_exec.c`).
  - The widescreen values at `0x00B6BEB8` and `0x004AC520` are single globals
    for the whole screen, but each split viewport has its own shape.
  - HUD placement, and performance with two viewports.
  - Also expose the horizontal and vertical choice
    (`ScriptCB_SetHorizontalSplitScreen`) in the overlay.
- [ ] **E3 Every mode.** Lift each gate the shell scripts and engine apply:
  - Training.
  - The single view on the Galactic Conquest strategy map.
  - Any filters on the split-screen map list.
  - Addon and PC maps.
  - The two-player cap on the Xbox Live path, if Direct IP ends up using it.
- [ ] **E4 Three and four players.** The Xbox profile screen already allows
  four. Check that three and four viewports render and play, then fix the HUD,
  camera and memory-budget problems that turn up.
- [ ] **E5 Split screen online.** On Xbox, split-screen players could join
  System Link games. Verify that over this port's LAN and Direct IP paths, and
  fix the network layer where more than one player per machine breaks it.
- [ ] **E6 One window or monitor per player** (optional).

## Open questions

Answer these early. Each one changes a plan above.

- **Which XBE was lifted?** Its build date is 2006-06-19
  (`docs/reference/xbe-analysis.json`), months after release. Is it the
  original disc, a later pressing, or the title update? The title update
  replaces `default.xbe` and four core `.lvl` files.
- **How does Lua run here?** What number type does BF2's Lua 5.0.2 build use,
  and does PC script bytecode run on it unchanged?
- **What do Xbox textures look like?** Are they swizzled in `tex_` chunks, and
  what is the Xbox shader format?
- **How is DLC checked?** What makes the game delete edited content, and where
  is that check?
- **Do three or four viewports actually render?** And how do they perform?
- **How much memory do large PC mods need?** Compare that with the guest's
  64 MB.
- **What is BF1's binary like?** Title ID, XDK version, and whether it's an
  LTCG build.

## Prior art and references

| Project | License | Use here |
| --- | --- | --- |
| [BAD-AL/SWBF2_Xbox_mod_effort](https://github.com/BAD-AL/SWBF2_Xbox_mod_effort) (XME) and its [wiki](https://github.com/BAD-AL/SWBF2_Xbox_mod_effort/wiki) (XW) | none stated | Xbox modding notes: addons, DLC layout, sound. Pandemic's shell Lua, `special_unluac`, map ports |
| [Gametoast/Documentation](https://github.com/Gametoast/Documentation) (GTD) | not stated | Mod tools docs for both games, per-platform ScriptCB lists, strings from the executables |
| [PrismaticFlower/swbf-unmunge](https://github.com/PrismaticFlower/swbf-unmunge) | MIT | `.lvl` reader for BF1 and BF2 on PC, PS2 and Xbox; BF1-to-BF2 conversion. Reference for D3 and C6 |
| [BAD-AL/LVLTool](https://github.com/BAD-AL/LVLTool) | MIT | `.lvl` editing for BF1 and BF2 |
| [Gametoast/ZeroMunge](https://github.com/Gametoast/ZeroMunge) | BSD-3-Clause | Munge front end |
| [Ben1138/LibSWBF2](https://github.com/Ben1138/LibSWBF2) | GPL-3.0 | Library for game and mod tools files. Read it; copying needs a compatible license |
| [Ben1138/SWBF2Phoenix](https://github.com/Ben1138/SWBF2Phoenix) | AGPL-3.0 | Unity reimplementation running the original compiled Lua |
| [sprucey149/openbf](https://github.com/sprucey149/openbf) | MIT | Rust engine for BF1 and BF2. Its README lists split screen for two to four players |
| [centrevilletech/battlefront-eternal](https://github.com/centrevilletech/battlefront-eternal) | GPL-3.0 | Rust engine for BF1 and BF2, with its own Lua 5.0 VM |
| [Gametoast/swbf2decomp](https://github.com/Gametoast/swbf2decomp), [OpenSWBF2/swbf2decomp](https://github.com/OpenSWBF2/swbf2decomp) | none | PC executable decompilations. Names and facts only |
| [Gametoast/SWBF2-Lua-API](https://github.com/Gametoast/SWBF2-Lua-API) | GPL-3.0 | Lua API documentation |
| [jcarpenter48/swbf2_tux](https://github.com/jcarpenter48/swbf2_tux) | MIT | BF1 maps for BF2 on Xbox |
| [sp00nznet/xboxrecomp](https://github.com/sp00nznet/xboxrecomp) | MIT | Upstream of the vendored `tools/xboxrecomp/`. Pull toolkit fixes from here |

Licenses are from each project's GitHub metadata as of 2026-12-29. Recheck one
before taking code from it.
