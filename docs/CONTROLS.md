# Controls

## Windows

An XInput controller uses the game's original controls. When using native PC Mouse and Keyboard (`mouse_input=1` in `bf2_recomp.ini`), controls follow standard PC FPS conventions with 1:1 raw mouse look and automatic cursor confinement:

| Mouse / Keyboard | In-Game Action | Xbox Control Equivalent |
| --- | --- | --- |
| **Mouse Move** | Look / Aim (1:1 Raw Input) | Right stick |
| **Left Click** | Primary Fire | Right Trigger |
| **Right Click** | Secondary Fire / Zoom (ADS) | Left Trigger |
| **Middle Click / Wheel** | Cycle Weapon | Y Button |
| **Mouse 4 (Thumb 1)** | Throw Grenade | White Button |
| **Mouse 5 (Thumb 2)** | Melee / Secondary Attack | Black Button |
| **W / A / S / D** | Movement | Left Stick |
| **Space** | Jump / Menu Select | A Button |
| **Left Ctrl / C / Alt** | Crouch / Combat Roll | B Button |
| **Left Shift** | Sprint | Left Stick Click |
| **R** | Reload Weapon | X Button |
| **E** | Enter Vehicle / Action / Interact | X Button |
| **Q / G** | Grenade | White Button |
| **F** | Melee / Secondary Weapon | Black Button |
| **1 / 2** | Primary / Secondary Weapon | Y Button |
| **3 / 4** | Special / Ability Equipment | White / Black Button |
| **V** | Toggle 1st / 3rd Person View | Right Stick Click |
| **Tab / M** | Scoreboard / Map & Command Posts | Back Button |
| **Esc / Enter** | Pause / Menu | Start Button |
| **Backspace / X** | Cancel / Menu Back | B Button |
| **Z** | Menu Select | A Button |
| **Arrow keys** | D-pad navigation | D-pad |
| **F1 / Home** | Toggle In-Game Settings Overlay (OSD) | — |
| **F9** | Toggle Mouse Capture & Release | — |
| **F11 / Alt+Enter** | Toggle Borderless Fullscreen | — |
| **F12** | Save In-Game Screenshot (`screenshots/`) | — |

## In-game settings overlay

Press **F1** or **Home** in the Windows D3D11 or native Linux OpenGL build to open the settings overlay.
- **Display & Graphics** changes the internal resolution, aspect ratio, display mode, window size, VSync, FPS cap, FidelityFX CAS, and FPS HUD. All of them apply immediately, without a restart.
  - **Internal 3D Resolution**: Native (the window's or screen's own pixels), Original (640x480), or 2x–8x. At 16:9, 3x is 1920x1080, 4x is 2560x1440, 6x is 3840x2160 (4K) and 8x is 5120x2880; other aspects widen or heighten the same steps (4x is 2560x1600 at 16:10 and 3360x1440 at 21:9).
  - **Aspect Ratio**: Auto (match the window or screen), 16:9, 16:10, 21:9, 32:9 or 4:3. The game draws a wider field of view and keeps the HUD in proportion: the picture is never stretched, only letterboxed when you pick a ratio other than the window's.
- **Controls & Aim**: Interactive tuning of Mouse Sensitivity, Horizontal/Vertical sensitivity multipliers, Stick Deadzone compensation curve, EMA smoothing, and Invert Y.
- **Audio / System Telemetry**: Real-time software master volume (0-100%) and mute toggle alongside live FPS, frame time, draw calls, and pipeline telemetry.
- **Network** shows the local and virtual addresses, UDP ports, active sockets, and packet counts. Restart after changing the port offset for another local instance.
- **Navigation**: Supports mouse clicking/dragging, keyboard (`Up`/`Down`/`Left`/`Right`/`Enter`/`Tab`/`Esc`), and gamepad D-pad. While open, background weapon firing and camera movement are muted. Clicking **`[ APPLY & SAVE TO INI ]`** (or closing the menu) atomically persists changes to `bf2_recomp.ini`, and **`[ RESET DEFAULTS ]`** restores stock defaults.

## Native Linux preview

SDL2 handles compatible controllers. Use Enter for Start, Z to select, X to go
back, and the arrow keys for the D-pad. The OpenGL build supports the mouse
and keyboard bindings above. F9 toggles mouse capture.
