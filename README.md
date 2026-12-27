# LastepOS

A hobby x86 operating system written from scratch: own bootloader, a freestanding C kernel, a graphical shell,
26 apps and games (Craft 3D, Maze 3D, Tetris, Breakout, Flappy Cat, Piano, 2048...), a pixel desktop pet with 169 animations,
and **Lastep AI** — a built-in assistant that talks to a real LLM through a serial-port bridge.

Boots in VirtualBox from a hand-made El Torito ISO (800x600 VBE, no external libraries).

**Русский:** хобби-операционная система с нуля: загрузчик, ядро на C, графическая оболочка, 26 приложений и игр, помощник Lastep AI с реальным ИИ.
**中文：** 从零编写的业余 x86 操作系统：引导程序、C 内核、图形界面、26 个应用和游戏，以及接入真实大模型的 Lastep AI 助手。

## Quick start
1. Install VirtualBox, create a VM (Type *Other/Unknown*, 512 MB RAM, no disk), attach `release/LastepOS.iso` as the optical drive.
2. Start it — the OS boots to the login screen (user `Guest` has no password).
3. Want the AI assistant? Follow the instructions in `docs/` (Notepad-friendly `.txt`):
   - `languages/EN-English/Instruction.txt`
   - `languages/RU-Русский/Instruction.txt`
   - `languages/ZH-中文/Instruction.txt`

## Features
- Own bootloader (BIOS, VBE linear framebuffer), protected-mode C kernel, no libc, integer math only
- Windowed GUI: sidebar dock, top bar, Start menu, Control Center, Notification Center, Spotlight search
- Futuristic + Frutiger Aero + neon design, dark "twilight" wallpaper, light/dark themes, 6 accents
- Apps: terminal, files (with persistence), browser, notes, calculator, paint, piano, Craft 3D, Maze 3D, Tetris, Breakout, Flappy Cat, timer, system monitor, settings...
- LEXE: tiny executable format and sample programs (`programs/`)
- Interface in 5 languages (RU / EN / ES / DE / FR)
- Sounds and animations, pixel pet, user accounts (Guest / Lastep admin)
- Lastep AI chat via COM1 → `bridge/bridge.py` (Ollama locally, or DeepSeek/OpenRouter/Groq/Mistral/OpenAI/Anthropic)

## Version history
Every build, from the very first to the latest, is in `release/versions/` (see also [CHANGELOG.md](CHANGELOG.md)).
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

## System languages
The whole interface can be switched between **Русский, English, Español, Deutsch, Français**:
Settings → *System language* (or terminal command `lang en|ru|es|de|fr`). English is the default; the choice is not saved after reboot yet.
Translations live in `tools/translations.txt` (one phrase per line: `ru¦en¦es¦de¦fr`); run `python3 tools/mki18n.py` to regenerate `i18n.h`.
To add a language: add a column, extend `LANG_NAME` in `gui.c`, and make sure the needed glyphs exist in the font (`tools/genfont.py`; Latin-1 accents are included).
Not translated yet: the built-in website pages and the Lastep AI canned answers (the real AI answers in Russian unless you change the prompt in `bridge/bridge.py`).

## Build from source
Requires Linux (or WSL), `gcc` with 32-bit support, `nasm`, `ld`, Python 3.
```
make iso        # produces LastepOS.iso
```
Sources: `kernel.c`, `gui.c` (shell and apps), `boot.asm`, `kernel_entry.asm`, `linker.ld`, `mkiso.py`, `programs/`, `tools/`.
`pet_acts.h` is generated by `tools/pet_acts.py`.

## Lastep AI: detailed setup guide

Lastep AI is a chat app inside the OS. The OS cannot reach the internet by itself, so it talks to your PC through a **bridge**:

```
LastepOS (VirtualBox) -> virtual COM1 -> TCP 127.0.0.1:4555 -> bridge/bridge.py (your PC) -> AI
```

Without the bridge the assistant still works, but only with its built-in canned answers.

### 1. What you need
- VirtualBox (any recent version) and the ISO from `release/LastepOS.iso`.
- Python 3 on your PC (python.org; on Windows tick **Add Python to PATH**). The bridge uses only the standard library, nothing to `pip install`.
- One AI source: **Ollama** (free, offline, no keys; recommended) **or** an API key.

### 2. Create the virtual machine (once)
1. VirtualBox -> New. Type **Other**, Version **Other/Unknown**, RAM **512 MB**, no hard disk.
2. Settings -> System -> Boot Order: put **Optical** first.
3. Settings -> Storage -> empty optical drive -> choose `release/LastepOS.iso`.
4. Settings -> **Serial Ports** -> Port 1:
   - Enable Serial Port: on
   - Port Number: **COM1**
   - Port Mode: **TCP**
   - Path/Address: **127.0.0.1:4555**
   - **Connect to existing pipe/socket: CHECKED** (very important)

### 3A. Option A - Ollama (free, offline, no keys)
1. Install Ollama from https://ollama.com.
2. Open a terminal (PowerShell on Windows) and download a small model (about 2 GB, first time only):
   ```
   ollama run qwen2.5:3b
   ```
   When the `>>>` prompt appears, type `/bye`.
3. Start the bridge:
   - Windows: double-click `bridge/start-ollama.bat`
   - Linux/macOS: `cd bridge && ./start-ollama.sh`
   - or manually: `OLLAMA_MODEL=qwen2.5:3b python3 bridge.py` (PowerShell: `$env:OLLAMA_MODEL="qwen2.5:3b"; python bridge.py`)
4. The bridge window must show **mode: AI** and waiting for the VM. Leave it open.

Any other Ollama model works too: set `OLLAMA_MODEL` to its name. Bigger models answer better but slower.

### 3B. Option B - cloud API key
Pick one provider, get a key in its dashboard, then (in the `bridge` folder):
```
# PowerShell (Windows)
$env:DEEPSEEK_API_KEY="YOUR_KEY"
python bridge.py

# Linux / macOS
export DEEPSEEK_API_KEY=YOUR_KEY
python3 bridge.py
```
Supported variables: `DEEPSEEK_API_KEY`, `OPENROUTER_API_KEY`, `GROQ_API_KEY`, `MISTRAL_API_KEY`, `OPENAI_API_KEY`, `ANTHROPIC_API_KEY`.
Optional: `MODEL` to choose a model name, `OPENAI_BASE_URL` for OpenAI-compatible servers.
Availability and prices depend on the provider and on your country; some providers block certain regions.
**Never publish or share an API key.** If a key leaks, revoke it in the provider's dashboard immediately.

### 4. Run (the order matters!)
1. **Start the bridge first** and keep its window open.
2. Then start the virtual machine (fully power it off before if it was running).
3. In LastepOS open the **Lastep AI** app (cat icon in the dock or Start menu) and ask something. The first answer from a local model can take up to a minute.

If you restart the bridge, **restart the VM as well**; VirtualBox does not reconnect the serial port by itself.

### 5. Test the link without any AI
Run `bridge/start-test.bat` (or `python bridge.py --mock`). The assistant will simply echo your message back. If that works, the serial link is fine.

### 6. Troubleshooting
| Symptom | Cause / fix |
|---|---|
| Chat says the bridge was not found | Bridge was started after the VM, was closed, or the port is wrong. Check COM1, TCP, `127.0.0.1:4555`, "Connect to existing" checked; start the bridge, then restart the VM. |
| VirtualBox error "DrvTCP ... REFUSED" at VM start | The bridge is not running yet. Start it first. |
| "No API key" in the bridge window | The environment variable is not set in *that* terminal window, or Ollama is not running. |
| Very slow answers | Local model on a weak PC. Use a smaller model, or an API key. The OS waits up to 60-90 s. |
| Answers only once, then nothing | Use the updated `bridge.py` from this repo (socket timeout fix). |
| Ctrl+C does not stop the bridge | Close the terminal window (Windows keyboards without Break key). |
| Replies are in Russian | The system prompt in `bridge/bridge.py` (`SYSTEM`) asks for Russian; change it to your language. |
| Answers are cut off | The OS chat window accepts about 380 bytes per answer (`MAXB`). |

### 7. Safety notes
The bridge sends your chat messages to the chosen AI provider (nothing leaves your PC with Ollama). Keys are read only from environment variables; do not hard-code them or commit them to Git.

## Security
Never commit API keys. The bridge reads keys only from environment variables.

## Credits
**Created by Lastep** — idea, design direction, testing and every decision about how the system should look and behave.

**Built with Claude (Anthropic).** Lastep directed the project step by step in conversation with Claude, and Claude wrote the code:
bootloader and kernel, GUI toolkit and fonts rendering, window manager and apps, games, sound engine, the pixel pet and its animation table,
the Lastep AI serial bridge, the build scripts and these docs. Lastep tested every build in VirtualBox and steered the result
(redesigns: Windows 98 → macOS/Windows 11 → Liquid Glass → sidebar → futuristic Frutiger Aero + neon → twilight).

## License
MIT — see [LICENSE](LICENSE).
