# Controls

## Windows

An XInput controller uses the game's original controls. When using native PC Mouse and Keyboard (`mouse_input=1` in `bf2_recomp.ini`), controls follow standard PC FPS conventions with 1:1 raw mouse look, automatic cursor hiding, and a custom Holo-HUD pointer in menus and the settings overlay:

| Mouse / Keyboard | In-Game Action | Menu Action | Xbox Control Equivalent |
| --- | --- | --- | --- |
| **Mouse Move** | Look / Aim (1:1 Raw Input, locked) | Move custom Holo-HUD cursor | Right stick |
| **Left Click** | Primary Fire *(rebindable)* | Accept / Select | Right Trigger / A Button |
| **Right Click** | Zoom / ADS *(rebindable)* | Back / Cancel | Right Stick Click / B Button |
| **Middle Click** | — *(rebindable)* | Y Action | Y Button |
| **Mouse Wheel** | Switch Primary (Up) / Secondary (Down) | Scroll Up / Down | White / Black / D-pad Up & Down |
| **Mouse 4 (Thumb 1)** | Secondary Fire / Grenade *(alt)* | Previous Tab / Page | Left Trigger |
| **Mouse 5 (Thumb 2)** | Switch Secondary Weapon *(alt)* | Next Tab / Page | Black Button / Right Trigger |
| **W / A / S / D** | Movement | Navigate | Left Stick |
| **Space** | Jump *(rebindable)* | Menu Select | A Button |
| **Left Ctrl / C / Alt** | Crouch / Combat Roll *(rebindable)* | — | B Button |
| **Left Shift** | Sprint *(rebindable)* | — | Left Stick Click |
| **R** | Reload Weapon *(rebindable)* | — | X Button |
| **X** | Lock-On (Starfighters / Vehicles / Launchers) *(rebindable)* | Menu Back | X Button / B (Menu) |
| **E** | Enter Vehicle / Interact *(rebindable)* | — | Y Button |
| **Q / G** | Secondary Fire / Grenade *(rebindable)* | — | Left Trigger |
| **1 / 2** | Switch Primary Weapon *(rebindable)* | — | White Button |
| **F / 3 / 4** | Switch Secondary Weapon *(rebindable)* | — | Black Button |
| **Tab / M** | Scoreboard / Map *(rebindable)* | — | Back Button |
| **Esc** | Pause | Back / Unpause | Start / B Button |
| **Enter** | Pause / Menu | Confirm / Start | Start Button |
| **Backspace / X** | — | Menu Back | B Button |
| **Z** | — | Menu Select | A Button |
| **Arrow keys** | D-pad navigation | D-pad navigation | D-pad |
| **F1 / Home** | Toggle In-Game Settings Overlay (OSD) | Toggle OSD | — |
| **F9** | Toggle Mouse Capture & Release (shows OS cursor) | Toggle OS cursor | — |
| **F11 / Alt+Enter** | Toggle Borderless Fullscreen | Toggle Fullscreen | — |
| **F12** | Save In-Game Screenshot (`screenshots/`) | Save Screenshot | — |

Press **F1** or **Home** and open the **KEYBINDS** tab to rebind any gameplay action live (keyboard keys or mouse buttons), then click **APPLY & SAVE INI** (or close the menu) to persist them in the `[Keybinds]` section of `bf2_recomp.ini`.

The Windows system cursor is hidden whenever the game window is focused and MKB mode is active (`F9` or Alt-Tab restores it). In active gameplay the mouse is locked and centered for raw 1:1 camera look; in BF2 menus and the `F1` overlay the custom Battlefront II Holo-HUD pointer is rendered directly by the GPU at the exact cursor hotspot.

## In-game settings overlay

Press **F1** or **Home** in the Windows D3D11 or native Linux OpenGL build to open the settings overlay.
- **Display & Graphics** changes the aspect ratio, VSync, FPS cap, FidelityFX CAS, and FPS HUD. Restart after changing the internal resolution.
- **Controls & Aim**: Interactive tuning of Mouse Sensitivity, Horizontal/Vertical sensitivity multipliers, Stick Deadzone compensation curve, EMA smoothing, and Invert Y.
- **Audio / System Telemetry**: Real-time software master volume (0-100%) and mute toggle alongside live FPS, frame time, draw calls, and pipeline telemetry.
- **Network** shows the local and virtual addresses, UDP ports, active sockets, and packet counts. Restart after changing the port offset for another local instance.
- **Navigation**: Supports mouse clicking/dragging, keyboard (`Up`/`Down`/`Left`/`Right`/`Enter`/`Tab`/`Esc`), and gamepad D-pad. While open, background weapon firing and camera movement are muted. Clicking **`[ APPLY & SAVE TO INI ]`** (or closing the menu) atomically persists changes to `bf2_recomp.ini`, and **`[ RESET DEFAULTS ]`** restores stock defaults.

## Native Linux preview

SDL2 handles compatible controllers. Use Enter for Start, Z to select, X to go
back, and the arrow keys for the D-pad. The OpenGL build supports the mouse
and keyboard bindings above. F9 toggles mouse capture.
