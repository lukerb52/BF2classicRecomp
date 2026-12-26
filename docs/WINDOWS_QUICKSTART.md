Battlefront II (2005) for Windows - v0.1.3
=========================================

1. Extract the entire ZIP into a folder you can write to.
2. Open Play Battlefront II.exe. The launcher automatically checks GitHub
   Releases on launch and updates itself while keeping your game_files,
   bf2_shader_cache.bin, bf2_recomp.ini settings, and saves intact.
3. On first launch, the tactical launcher detects your CPU, GPU, VRAM, RAM, and
   display refresh rate and automatically applies the best settings profile in
   bf2_recomp.ini (2x 1280x720 HD exact occlusion with 16x AF and native
   60 Hz pacing on 2 GB dGPUs, plus true 16:9 1920x1080 FHD at 3x and
   2560x1440 QHD at 4x; you can adjust settings or re-run Auto-Tune anytime).
4. Choose your original Xbox Battlefront II (2005 Rev 1) ISO or the folder
   containing default.xbe, Data, and media. Setup needs roughly 3.5 GiB free.
5. Click PLAY BATTLEFRONT II to launch!

Useful controls & flags:
- F1 or Home: Open the in-game Tactical Holo-HUD settings & live telemetry menu
  (Display, Window Size, Occlusion Culling, Controls, Audio HRTF, Frame-Time
  Graph, and LAN Network status).
- F9: Toggle mouse lock | F11 / Alt+Enter: Fullscreen | F12: Screenshot
- Play Battlefront II.exe --quick-launch: Skip the launcher UI and jump straight in.
- Play Battlefront II.exe --auto-tune: Re-detect hardware and rewrite bf2_recomp.ini.
- Play Battlefront II.exe --check-update: Check GitHub Releases for a newer version.
- Play Battlefront II.exe --no-update: Skip the automatic update check on launch.

Requires 64-bit Windows 10 or 11 with Direct3D 11 and standard Windows media
features. Updates are applied automatically on launch (or you can extract the
next ZIP into the same folder manually); your game_files, bf2_shader_cache.bin,
settings, and saves remain intact.

Project source and support
https://github.com/sageajnz-create/BF2classicRecomp
