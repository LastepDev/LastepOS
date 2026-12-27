# LastepOS version history

All builds are in `release/versions/`. Only #01 and #13 are original build artifacts.
#02-#12 were **rebuilt from saved source snapshots** of the project and compiled together with the current
kernel, fonts and build scripts; they were checked to compile and link, but **not boot-tested in VirtualBox**.
Dates are approximate (taken from file timestamps). Early intermediate versions between #01 and #02 were not kept.

| # | File | Date | What it is |
|---|------|------|------------|
| 01 | `01-MiniOS-0.1-first-console-2026-12-09.iso` | 2026-12-09 | **First version, MiniOS.** Own bootloader and C kernel, text console (`minios>`). Original build. |
| 02 | `02-early-gui-2026-12-11.iso` | 2026-12-11 | First graphical shell, renamed to LastepOS: windows, taskbar, first apps. |
| 03 | `03-menus-and-users-2026-12-17.iso` | 2026-12-17 | Title-bar menus and drop-down menus, login screen, users (Guest / Lastep admin). |
| 04 | `04-more-apps-2026-12-17.iso` | 2026-12-17 | More apps, built-in website browser, files persistence, LEXE programs. |
| 05 | `05-games-and-3d-2026-12-19.iso` | 2026-12-19 | Games and 3D: Craft, Memory, Pong, Maze 3D, sounds. |
| 06 | `06-v0.9-ai-assistant-and-pet-2026-12-23.iso` | 2026-12-23 | v0.9: Win11-style Start menu + macOS top bar/dock, Lastep AI assistant with the serial bridge to a real LLM, pixel desktop cat. |
| 07 | `07-v0.9-pet-animations-and-photo-logo-2026-12-24.iso` | 2026-12-24 | 169 pet animations, photo cat logo, warning toasts. |
| 08 | `08-v1.0-new-shell-2026-12-25.iso` | 2026-12-25 | **LastepOS 1.0**: Control Center, Notification Center, Spotlight, 26 apps (Tetris, Breakout, Flappy Cat, Timer, Monitor), more sounds, new desktop layout. |
| 09 | `09-v1.0-design2-colors-2026-12-26.iso` | 2026-12-26 | New "Lagoon" palette, floating pill menu bar, dock as tiles. |
| 10 | `10-v1.0-sidebar-futuristic-2026-12-26.iso` | 2026-12-26 | Sidebar dock layout, bottom status bar, futuristic app style (cut corners, HUD brackets). |
| 11 | `11-v1.0-futuristic-aero-2026-12-26.iso` | 2026-12-26 | Futuristic + Frutiger Aero: glossy buttons, bubbles, glass title bars. |
| 12 | `12-v1.0-neon-twilight-2026-12-27.iso` | 2026-12-27 | Neon glow + dark twilight theme, bright moon-over-mountains wallpaper, stronger shadows. |
| 13 | `13-v1.0-final-5-languages-2026-12-27.iso` | 2026-12-27 | **Latest.** Interface in English (default), Russian, Spanish, German, French. Same as `release/LastepOS.iso`. |
