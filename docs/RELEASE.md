# RecompLauncher release readiness

## Current evidence

| Target | Evidence | Release status |
| --- | --- | --- |
| Windows x64 | `v0.1.1` rebuilt cleanly with MSVC (`swbf2_recomp.exe` + dark Star Wars auto-tuning `Play Battlefront II.exe`): eliminates PFB flush spin loop (`xbox_Nv2aKickFlush`), skips CPU depth RAM clear when GPU clears resident depth (`clear_ms` 15×–45× faster), caches hot `getenv()` calls, adds D3D11.1 4 MB constant buffer ring + expanded persistent VSH/IB span & small-buffer caches, AVX2 pushbuffer block copies + pure-NOP fast skip, O(1) `note_texture_use` hash, `timeBeginPeriod(1)` + monotonic FPS pacer, true 16:9 `1920x1080` FHD internal scaling at `3x` (`RECOMP_ASPECT=16:9`), window title flicker fix (`fb_present.c`), and upgraded Auto-Tune (never downgrades 2 GB dGPUs to `640x480` or `4x` AF). Live Coruscant 3D combat on `i5-6200U` + `GeForce 940M` jumped from `33.5–39.9 FPS` (`v0.1.0`) to **`61.6 FPS` locked** (`2x 1280x960 exact`, `clear_ms` `21.6ms`), **`43.6–58.2 FPS`** (`3x 1920x1080 FHD exact`, `16x` AF), and **`53.6–68.1 FPS`** (`3x 1920x1080 FHD conservative`, `16x` AF), with `0` audio underruns (`12x512` XAudio2) and zero title flicker. Verified 5/5 CTest and 7/7 launcher unit tests. | `v0.1.1` release ready on GitHub Releases (`BF2classicRecomp-v0.1.1-Windows-x64.zip` + `SHA256SUMS`). |
| Native Linux x64 | Portable Ubuntu 24.04 OpenGL `v0.1.0-preview.7` (`08bd5f0`) added `fps_limit=60`, `audio_buffer_count=8`, and `tools/build_linux_release.sh`. Post-preview.7 `fba6536` fixed troop selector depth occlusion across OpenGL, D3D11, and software rasterization: rebuilt in Ubuntu 24.04 (`glibc 2.38+`, `libSDL2`/`libepoxy`), passed 5/5 `bf2_recomp` CTest, 3/3 `nv2a-raster-batch` CTest (including `nv2a-depth-write-mask`), 3/3 `nv2a-ffp-backend` CTest, 4/4 `gpu-world` OpenGL modes on RX 6650 XT, and live troop selector testing (`out/preview7-troopfix/`). Recovered `121f044` fixes buffered ADPCM reads where XBE image and contiguous GPU physical addresses overlap; the combined runtime passed 5/5 main CTest and 1/1 `apu_phys`, and the user confirmed the battle screech was fixed on Bazzite/PipeWire (`logs/live-monitor/run-20261130-154120-audio-dma-troopfix/`). Earlier `preview.6` runtime matrix on CachyOS (RX 6650 XT) also verified clean-profile 2× Coruscant match through Defeat, Awards/Team Stats, profile reload, 1×–4× OpenGL, `RECOMP_GPU_WORLD=0` fallback, `F1`/`Home` overlay, MKB input, System Link LAN, and Direct IP. | `main` and `codex/linux-preview-7` include the troop selector and recovered ADPCM fixes. Needs release tag/asset refresh alongside Windows rebuild, plus cross-machine LAN, Windows speaker listening, physical controller, and Bazzite handheld QA. |
| Proton and Wine | Preview.5 Windows runtime reached Coruscant combat through Proton CachyOS 11.0 SLR and DXVK (43.9 FPS at 1× / 43.3 FPS at 2×) and booted cleanly to 3D Coruscant (`draw #938400`) under Wine 11.23 with `RECOMP_AUDIO_NO_OUTPUT=1`. | Secondary compatibility path; Bazzite and full-match acceptance are pending. |

The CachyOS readings are from the renderer HUD during a scripted Coruscant combat sequence. The [port handoff](../HANDOFF.md) records frame times, window sizes, and run settings. See the [port history](history/port-log.md) for earlier results.

The Windows desktop hub was checked in Edge and in its native WebView2 window. The native hub launched an isolated test executable, received its exit event, captured more than 4 MiB of process output, and displayed the expected 40-line log tail. The live runtime smoke verified F1 and Home, Enter suppression while the overlay was open, and settings persistence across restart. The local runtime evidence is under `logs/overlay-smoke/run-klhejvq2/`.

## Native Linux packaging

Build on Ubuntu 24.04 (x86-64) for the glibc 2.38 compatibility floor.
Configure a CMake Release build with `-DBF2_ENABLE_OPENGL=ON`, build it, and
run CTest. To stage the runtime, package defaults, quickstart and notices, run
`sh tools/build_linux_release.sh <path-to-swbf2_recomp> <output.tar.gz>`.
Extract the archive into a fresh directory and use `sha256sum -c SHA256SUMS`
to verify its contents before testing it with local disc files.

## Windows setup and packaging

The [player quickstart](WINDOWS_QUICKSTART.md) ships in the ZIP. The setup executable has its own Python and Tk runtime. It verifies the known Xbox executable, imports the player's ISO or extracted disc folder, and opens the game. Subsequent launches reuse the imported files. Keep the live INI, disc files, and saves in the same directory when updating.

Build from the repository root on Windows with 64-bit Python 3.14 and Tkinter. Set `$vcRuntime` to the x64 `vcruntime140.dll` in your Visual Studio REDIST directory. [Microsoft app-local deployment guidance](https://learn.microsoft.com/en-us/cpp/windows/redistributing-visual-cpp-files)

```powershell
python -m venv out/windows-release/tools
& out/windows-release/tools/Scripts/python.exe -m pip install -r tools/windows_requirements.txt
& out/windows-release/tools/Scripts/python.exe tools/build_windows_release.py `
  --runtime bf2_recomp/build/Release/swbf2_recomp.exe `
  --vc-runtime $vcRuntime --version v0.1.0-preview.6
```

The builder accepts an existing Windows x64 game executable and creates an allowlisted ZIP in `out/windows-release/`. The ZIP contains the setup application, game runtime, a Visual C++ DLL, a configuration template, quickstart, manifest, and notices. The existing CMake install remains available for development and Wine packaging.

The [launcher manifest](../recomplauncher.json) points to the same graphical setup application and declares the save locations. The schema check passed. RecompLauncher Easy Setup and an install from the catalog still need testing through the actual launcher.

## Catalog submission

RecompLauncher installs packages from GitHub Releases. A catalog submission uses the developer account associated with the GitHub repository and goes through RecompLauncher review. Confirm the published catalog entry by opening its game page and installing the listed asset. [Developer guide](https://github.com/elripalda/RecompLauncher/blob/main/docs/DEVELOPERS.md) · [PC submission form](https://recomplauncher.com/submit?platform=pc)
