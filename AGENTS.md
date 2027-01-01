# AGENTS.md

How to work in this repository. Read this first. [ROADMAP.md](ROADMAP.md) says
where the port is going, and [HANDOFF.md](HANDOFF.md) holds the latest
verification notes.

## The project

This is a static recompilation of the original Xbox *Star Wars: Battlefront II*
(2005), plus the host runtime that runs it natively on x86-64 Windows and Linux.
Players supply their own disc. The repository never contains game data.

This fork (`origin`, `lukerb52/BF2classicRecomp`) sets out to make the ultimate
version of BF2. It builds on `sageajnz-create/BF2classicRecomp` (`upstream`),
an actively maintained recompilation of the Xbox game, and adds what upstream
doesn't aim for:

- Run *Star Wars: Battlefront* (2004, Xbox) as well, with the maps of both games.
- Load any mod the PC version of BF2 can load.
- Split screen in every mode.
- Replace lifted Xbox code with native code until only the maps and assets are needed.

Working with upstream ([ROADMAP.md](ROADMAP.md#upstream) has the details):

- **Upstream is the base, not a rival.** Its fixes to accuracy, rendering,
  controls and performance flow into this fork. The fork's own effort goes to
  the four goals.
- **Take every upstream release.** Run `git fetch upstream`, merge
  `upstream/main` into `master`, rerun the checks below, and add any new `gen/`
  patches to the ledger.
- **Send generic fixes back.** Bug, build and platform fixes that fit upstream's
  aim go to upstream as pull requests. Make those branches from `upstream/main`
  and keep fork features out of them.
- **Stay mergeable** (rule 10).

Branches:

- `master` is the mainline. Branch from it and merge back into it.
- `main` mirrors `upstream/main`. Only fast-forward it; never commit to it.
- `xiso_file_picker` is upstream PR #2: the disc-setup GUI, v0.1.4 merged in,
  and the Linux build fix `189af63`. It was still open on 2026-12-29.
- `master` doesn't have upstream v0.1.4 (`e674cf9`) yet. See ROADMAP Phase 0.

## Layout

| Path | Contents |
| --- | --- |
| `bf2_recomp/src/recomp/gen/` | Lifted C from BF2's `default.xbe`: 85 chunks holding 21,006 functions, plus `recomp_dispatch.c`, `recomp_funcs.h`, `recomp_types.h` (the ABI macros). Most files are 1–3 MB. |
| `bf2_recomp/src/` | BF2 host code. `main.c` boots and maps INI keys to env vars. `recomp_manual.c` holds the overrides. Renderers: `gpu_world.c` (D3D11), `gpu_world_gl.c` (OpenGL), `gpu_shader_jit*.c`. Also `xnet_hle*.c` (network), `display_mode.c` and `widescreen.c`, `overlay_*.c` (F1 menu), `game_setup.c` (disc picker), `cmdline_parser.c`. |
| `bf2_recomp/tests/` | `check_*.c` unit checks (CTest), plus the renderer fixtures in `gpu_world/` and `gpu_vsh/` |
| `tools/xboxrecomp/tools/` | Python recompiler pipeline: `xbe_parser`, `disasm`, `func_id`, `abi_analysis`, `recomp`, `split`, plus the `conformance` and `diff` oracles |
| `tools/xboxrecomp/src/` | The runtime, meant to be game-agnostic. `kernel/` (kernel HLE, NV2A pushbuffer executor, memory layout), `apu/`, `usb/`, `input/`, `video/`, `platform/` (Win32 API on POSIX) |
| `tools/xboxrecomp/docs/` | Toolkit docs. Pipeline: `pipeline/`. Runtime: `technical/`. Every `RECOMP_*` switch: `runtime/environment-variables.md`. Decomp workflow: `DECOMP.md`. |
| `launcher/` | Optional Tauri desktop hub, including a mod manager for `addon/` |
| `tools/*.py`, `tools/build_*` | Windows setup and auto-updater, release packaging, live overlay check |
| `docs/` | User docs. `docs/history/port-log.md` is upstream's 128 KB engineering log; grep it before re-investigating a bug. |

## How it runs

- **Registers.** Guest registers are thread-local globals: `g_eax` through
  `g_edi`, plus `g_esp`. Inside lifted bodies, `eax` and friends are macros or
  locals. x87 state lives in `g_fp_stack` and `g_fp_top`.
- **Memory.** Guest memory goes through `MEM8`, `MEM16`, `MEM32` and `MEMF`,
  which read `addr + g_xbox_mem_offset`. The guest sees 64 MB of RAM, its
  mirrors, and the contiguous window at `0x80000000`.
- **Calls.**
  - A direct call is a plain C call: `PUSH32(esp, ret); RECOMP_ABI_CALL(va, sub_X)`.
  - An indirect call goes through `RECOMP_ICALL*`. That tries
    `recomp_lookup_manual()` in `recomp_manual.c`, then the generated table in
    `recomp_dispatch.c`, then the kernel thunks.
- **`default.xbe` is still needed at runtime.**
  - `main.c` reads it, and `xbox_MemoryLayoutInit` copies its headers and
    sections into guest RAM.
  - The kernel bridge then patches the import thunk table at `0x00445C00`.
  - The lifted code matches one build (2006-06-19, see
    `docs/reference/xbe-analysis.json`). Nothing yet checks that the player's
    XBE is that build.
- **Most XDK libraries run as lifted code against emulated hardware (LLE).**
  - D3D8 (LTCG) writes an NV2A pushbuffer. `kernel/nv2a_pb_exec.c` executes it
    on `gpu_world*.c`, with a CPU rasterizer as the fallback.
  - DSOUND drives the MCPX APU model in `apu/`, output through XAudio2 or SDL2.
  - XAPI/XPP input goes through the USB OHCI and gamepad model in `usb/`, then
    to host XInput or SDL.
- **Native replacements (HLE).**
  - The kernel: `kernel/kernel_bridge.c`, `kernel_file.c`, `kernel_path.c`,
    threads and sync.
  - 49 XNet, WinSock and XOnline entry points, via `xnet_hle_guest.c` and
    `xnet_hle.c`.
- **Settings.**
  - `bf2_recomp.ini` keys become `RECOMP_*` environment variables (`main.c`).
    Any `RECOMP_*` key passes through, and a variable already set in the
    environment wins.
  - Saves go to `<game_dir>/saves` unless `RECOMP_SAVE_DIR` is set.
- **Guest paths** (`kernel/kernel_path.c`).
  - `D:` is the game directory.
  - `T:\$c\<id>` (the DLC area) maps to `<game_dir>/addon/<id>`.
  - `-mod <id>` overlays one mod's files on the game directory.

## Build and test

Verified 2026-12-29 on Artix Linux (GCC 16, Clang 23, CMake 4.5, Ninja):

```sh
# Main dev build: native Linux, OpenGL renderer. Six CTest checks.
cmake -S bf2_recomp -B out/build-linux-gl -G Ninja -DCMAKE_BUILD_TYPE=Release -DBF2_ENABLE_OPENGL=ON
cmake --build out/build-linux-gl
ctest --test-dir out/build-linux-gl --output-on-failure

# Makefile build (clang + lld by default). `test` adds the runtime suites
# (kernel paths, input, APU, MMX/XMM): 14 binaries. Headless needs the dummy driver.
make -C bf2_recomp BUILD_DIR=../out/build-make -j"$(nproc)"
SDL_VIDEODRIVER=dummy make -C bf2_recomp BUILD_DIR=../out/build-make test

# OpenGL renderer fixtures: 7 tests. They need a GL context; on a headless host use xvfb-run.
cmake -S bf2_recomp/tests/gpu_world -B out/tests/gpu-world-gl -DCMAKE_BUILD_TYPE=Release
cmake --build out/tests/gpu-world-gl
xvfb-run -a ctest --test-dir out/tests/gpu-world-gl --output-on-failure
```

- **Build cost.** A clean build compiles about 140 MB of generated C. Editing
  one generated chunk rebuilds only that chunk.
- **Windows** (MSVC + `fxc`) is in [docs/BUILD.md](docs/BUILD.md) and can't be
  built from Linux. If a change touches Windows-only code, say it was not
  compiled. That covers `gpu_world.c`, `gpu_shader_jit.c`, `gpu_resolve.c`,
  `video/fb_present.c`, `video/gpu_present.c`, and the XAudio2 and XInput paths.
- **No test runs the game.** Gameplay needs the disc files, usually a
  `game_dir` in `bf2_recomp.ini` or `bf2_recomp/game_files/`. Without them,
  in-game behaviour is unverified: say so, and leave the in-game check to the
  owner.

## Rules

1. **Fix things host-side first**: the runtime, the renderers, or
   `recomp_manual.c`. Patch generated code only when the behaviour has to change
   inside a lifted function.
2. **Overrides in `recomp_manual.c` only catch indirect calls.** A function
   reached by a direct call needs its generated body patched, or the
   generator's `--exclude-manual`.
   - Read arguments from `g_ecx` and `MEM32(g_esp + 4 * k)`, and leave the
     result in `g_eax`.
   - Pop the return address plus any callee-cleaned arguments
     (`g_esp += 4 + 4 * n`).
   - A wrapper may call the original `sub_X()`.
3. **Keep hand patches in `gen/` tiny.**
   - Change one statement and call a named function in a normal source file, the
     way `widescreen.c`, `xnet_hle_guest.c` and `nv2a_pb_set_semaphore_target`
     are reached.
   - Add a short comment at the patch, and a row to the ledger below.
   - Regeneration wipes every patch. The ledger is how they come back.
4. **Most generated files are 1–3 MB.** Grep them with a few lines of context and
   never open one whole. Most edit tools refuse files this size, so patch with
   a targeted search-and-replace, check the diff, and never reformat.
5. **Keep LF line endings and stage explicit paths.** Check `git diff --stat`
   for whole-file churn in `gen/`. An NTFS checkout once turned about 760 files
   into CRLF diffs.
6. **Never commit game data.** That means XBE, ISO and XISO images, `.lvl`
   files, extracted disc trees, saves and captures. `.gitignore` covers
   `local/`, `bf2_recomp/game_files/`, `out/`, `logs/` and `saves/`.
7. **Guest addresses belong to one build of one title.** BF2 is title
   `0x4C41001A`, XDK 5849, an LTCG build. Keep its addresses in `bf2_recomp/`,
   not `tools/xboxrecomp/src/`, so the runtime can also serve Battlefront
   (2004).
   - BF2-specific code already in the runtime: the key layout in
     `input/mkb_input.c`, the ADPCM-in-image resolver in `apu/apu_core.c`, and
     quirks in `kernel/nv2a_pb_exec.c`.
   - When you touch one of these, move it behind a per-title hook.
8. **Native replacements are checked against the lifted original.** Use
   `tools.conformance` or `tools.diff`, or a recorded A/B run, and keep the
   lifted version selectable until the native one is proven (see ROADMAP Track B).
9. **Check a license before taking code.**
   - MIT and BSD projects are fine to borrow from, with credit (swbf-unmunge,
     LVLTool, OpenBF).
   - GPL and AGPL code needs a deliberate license decision first (LibSWBF2,
     SWBF2Phoenix, Battlefront Eternal).
   - The PC decompilations have no license: take names and facts, never code.
   - xemu's LGPL files in `tools/xboxrecomp/` keep their notices (`NOTICE`).
10. **Stay mergeable with upstream.**
    - Put fork features in new files, such as `bf2_recomp/src/native/` or a new
      module, and reach them through small hooks. Upstream's edits to the same
      code then still merge cleanly.
    - Don't reformat, rename or reorganize upstream's files.
    - Give a fork feature that changes how the game plays a setting, so the
      stock behaviour stays one switch away for comparison.
11. **Commit only when asked.**

## Hand-patch ledger (`bf2_recomp/src/recomp/gen/`)

These are the patches that landed after the initial import (`f646e1a`). No
pristine generator output exists to diff against, so that import may contain
more.

| File | Function | Change | Host side |
| --- | --- | --- | --- |
| `recomp_0029.c` | `sub_002292C0` | `xnet_guest_sub_002292C0(); return;` | `xnet_hle_guest.c` |
| `recomp_0031.c` | `sub_0024E150` (GUI update) | Calls `bf2_text_entry_frame()` first | `text_entry.c` |
| `recomp_0038.c` | `sub_002C0A70` | Both view-ratio stores to `0x00B6BEB8` call `bf2_widescreen_view_ratio_bits()` | `widescreen.c` |
| `recomp_0038.c` | `sub_002C8C20` | The HUD-factor store to `0x004AC520` calls `bf2_widescreen_hud_scale_bits()` | `widescreen.c` |
| `recomp_0075.c` | 20 XOnline entries, `0x003BD9C0`–`0x003BE0D4` | `xnet_guest_sub_X(); return;` | `xnet_hle_guest.c` |
| `recomp_0078.c` | 29 XNet/WinSock entries, `0x003E043A`–`0x003E12EA` | `xnet_guest_sub_X(); return;` | `xnet_hle_guest.c` |
| `recomp_0080.c` | `sub_0041EFE6` (DSOUND) | Guards bad voice-table pointers and returns `0x88780032` | `recomp_manual.c` wrapper too |
| `recomp_0082.c` | `sub_0042A0A0` | Replaces the kickoff spin on `+0x100410` with `xbox_Nv2aKickFlush()` | `kernel/xbox_memory_layout.c` |
| `recomp_0082.c` | `sub_0042AD30`, `sub_0042B650` | `nv2a_pb_set_semaphore_target(eax)` and `(0)` | `kernel/nv2a_pb_exec.c` |

Upstream v0.1.4 adds three more. They are not on `master`:

| File | Function | Change |
| --- | --- | --- |
| `recomp_0014.c` | `sub_001226F0` | A mouse flag at `MEM8(esp + 0x16)` skips the stick range and unit-circle clamps |
| `recomp_0031.c` | `sub_0025A530` | Calls `bf2_mkb_apply_direct_look(MEMF(esp + 0x18))` |
| `recomp_0082.c` | `sub_00429C40` | A spin-wait calls `xbox_GuestSpinPause()` |

## Known BF2 guest addresses

The XBE sections tell you what an address belongs to:

| Section | Range | Contents |
| --- | --- | --- |
| `.text` | from `0x00011000` | Game code, CRT and some XAPI |
| `D3DX` | `0x003AFF60` | D3DX8 |
| `XONLINE` | `0x003BD9C0` | XOnline |
| `XNET` | `0x003E0360` | XNet and WinSock |
| `XMV` | `0x003F3300` | Video playback |
| `DSOUND` | `0x0041AE60` | DirectSound |
| `D3D` | `0x004279C0` | D3D8 (LTCG) |
| `XGRPH` | `0x0043ACC0` | XGraphics |
| `XPP` | `0x0043CD00` | Peripherals and input |
| `.rdata` | `0x00445C00` | Starts with the kernel thunks |
| `.data` | `0x00498600` | Data |

The full section list is in
[docs/reference/xbe-analysis.json](docs/reference/xbe-analysis.json).

| Address | What it is | Where it's used |
| --- | --- | --- |
| `0x00B6BEB8` | View ratio, height/width float (9/16 or 3/4) | `widescreen.c` |
| `0x004AC520` | HUD x-factor (3/4) | `widescreen.c` |
| `0x004AAB58` | Viewport count for split screen. Zero causes a SIGFPE in `sub_00074DD0` | `recomp_manual.c` |
| `sub_0004E640` | Sets the viewport count, clamped to 1–4. Probably `ScriptCB_SetSplitscreen`, which the shell scripts call with the number of ready players; unconfirmed | `gen/recomp_0004.c` |
| `0x00046280` | `ScriptCB_GetOnlineService` | `recomp_manual.c` |
| `0x000467A1` | `ScriptCB_SetConnectType` | Named in a `recomp_manual.c` comment |
| `0x0004AF10`, `0x0004AF30` | `ScriptCB_IsSpecialJoinPending`, `ScriptCB_IsCmdlineJoinPending` | `recomp_manual.c` |
| `0x0004B000`, `0x0004B110` | `ScriptCB_BeginJoinIP` and its special-join variant | `recomp_manual.c` |
| `0x004EBEA8` | LAN connect flag, set to 1 for LAN. `0xB73FA8` and `0x4AA990` are the dedicated and WAN flags, cleared for LAN | `recomp_manual.c` |
| `0x0043CF84` | XPP memory-unit enumeration, stubbed to find none | `recomp_manual.c` |
| `0x004393CC` | Guest event signalled by the D3D software-method path | `main.c` |
| `sub_0024E150` | GUI update, once a frame: gathers pad input per viewport, then dispatches each viewport's events (`sub_0024F020`) to Lua | `text_entry.c`, `gen/recomp_0031.c` |
| `sub_0024F280` | Posts a GUI input event `(viewport, input, value)`, stdcall. Input numbers index the name table at `0x004AAA28` (`Accept`=0 … `Misc`=2 … `KeyDown`=0x20), which Lua sees as `Input_<name>` | `text_entry.c` |
| `0x004AA9F0` | Pointer to the four GUI viewports, 0x24C bytes each: screen name at +0x34, popup name at +0x74, error-box name at +0xB4 | `text_entry.c` |

When you identify a function or global, add it here. ROADMAP Track A turns this
table into a generated symbol map. Good sources of names:

- Gametoast's per-platform ScriptCB lists (`ScriptCB_Functions/XBOX.txt` in
  Gametoast/Documentation).
- Pandemic's shell scripts, mirrored in BAD-AL/SWBF2_Xbox_mod_effort.

ROADMAP.md links both.

## Known gaps in the tooling

- **The generator run isn't reproducible from the repo.** The command line and
  analysis inputs were never committed (seeds, icall feedback, names). Tool
  outputs are gitignored.
- **`tools/windows_setup.py` still auto-updates from upstream's releases**
  (`GITHUB_REPO`), and `docs/WINDOWS_QUICKSTART.md` links upstream. Upstream
  ships often (v0.1.4 came out on 2026-12-29), so a Windows build of this fork
  left as is would replace itself with upstream's next release. Retarget both
  before shipping one.
- **No CI.** Run the checks above yourself.

## Keeping notes current

- When you add a patch or identify a symbol, update the ledger and address
  tables in this file.
- When a roadmap item lands or new work turns up, update [ROADMAP.md](ROADMAP.md).
- Put what was verified, how, and on which machine at the top of
  [HANDOFF.md](HANDOFF.md).
