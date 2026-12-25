# Touhou 16: Hidden Star in Four Seasons — Nintendo Switch Port
*(東方天空璋　～ Hidden Star in Four Seasons.)*

![Platform](https://img.shields.io/badge/Platform-Nintendo%20Switch-e60012?style=for-the-badge&logo=nintendoswitch&logoColor=white)
![Status](https://img.shields.io/badge/Status-Playable-brightgreen?style=for-the-badge)
![License](https://img.shields.io/badge/Port%20Code-CC0%201.0-blue?style=for-the-badge)

A native homebrew port of ZUN's 2017 bullet hell **Touhou 16: Hidden Star in Four Seasons** for the **Nintendo Switch** (Horizon OS).

This build runs the portable version of the [johnthreekay/th16](https://github.com/johnthreekay/th16) decompilation, compiled **natively for ARM64** (no wasm, no emulation) on SDL2 with a Direct3D 9 to OpenGL layer — no Linux, Box64 or Wine involved.

Companion to the [Touhou Switch ports](https://github.com/saekaze/touhou-switch), with the same `touhou16.nro` + `sd:/switch/touhou/touhou16/` layout.

---

## 🆕 First release (1.00a-r1)

* 🍁 **The whole game:** Reimu, Cirno, Aya and Marisa with the four seasons, all 6 stages and Extra, Practice, Spell Practice and replays.
* ⚡ **Faster GPU profile in handheld.** With full RAM, the port asks the system for its 460.8 MHz GPU profile (one of the Switch's own handheld profiles, not an overclock).
* 🔊 BGM streamed straight from `thbgm.dat`.

---

## ✨ Key Features

* ⬛ **OLED-Friendly Pillarboxing:** the original 640×480 picture is scaled to the screen height with pure black bars.
* 🔊 **Full Audio:** sound effects plus BGM streamed out of your `thbgm.dat` (no conversion step).
* 🎮 **Sane, Remappable Controls:** Joy-Con and Pro Controller with the same default layout as every other Touhou Switch port (B shoot, A bomb, L/ZL focus, R/ZR skip, + pause); the in-game **Key Config** can rebind them.
* 🈂️ **Japanese Text Without Windows:** the console's own Japanese font is used, or `msgothic.ttc` if you add it.
* 🌏 **Language-Aware Title:** hbmenu shows `東方天空璋　～ Hidden Star in Four Seasons` on consoles set to 日本語 and the romanised title everywhere else.
* 💾 **Saves Next to the Data:** `th16.cfg`, `scoreth16.dat`, replays (`replay/`) and snapshots (`snapshot/`) are written into the SD folder the game loaded from.

---

## 📥 Installation Guide

> ⚠️ **Disclaimer:** In compliance with ZUN's guidelines and copyright law, this repository contains **ONLY the homebrew engine code**. No game assets are distributed. You must legally own a copy of *Touhou 16: Hidden Star in Four Seasons v1.00a*.

### 1. SD Card File Structure

1. Ensure your Nintendo Switch is running custom firmware (Atmosphère CFW).
2. Download the latest `touhou16.nro` from the [Releases](../../releases) tab (or build from source).
3. Create the folder `sd:/switch/touhou/touhou16/` and copy the following into it:

```text
sd:/switch/touhou/touhou16/
    ├── touhou16.nro          # Nintendo Switch homebrew executable
    ├── th16.dat              # Main game archive (v1.00a)
    ├── thbgm.dat             # Background music archive
    └── msgothic.ttc          # MS Gothic (C:\Windows\Fonts) - optional
```

`thbgm.dat` is optional (there is no music without it). `msgothic.ttc`, `msmincho.ttc` and `meiryo.ttc` are optional too.

**Recommended place: `sd:/switch/touhou/touhou16/`.** Keeping every Touhou port in one `sd:/switch/touhou/` folder (`touhou6`, `touhou7`, `touhou8` …) is much tidier than a separate folder per game. Other places still work: the port first looks in its own folder (wherever the NRO is), then for a `th16` / `touhou16` folder directly on the SD card, in `switch/`, `touhou/`, `switch/touhou/`, `games/` or `roms/`.

> 💡 Launch hbmenu through a game (hold **R** while starting any game). This gives the port full RAM and lets it use the faster GPU profile. From the album the profile request is skipped.

### 2. Launching

Run `touhou16.nro` from the **Homebrew Menu (hbmenu)**, **Sphaira launcher**, or a home screen forwarder. If `th16.dat` is missing, the port says so and lists the folders it checked. `th16-switch.log` and `log.txt` are written next to the saves.

---

## 🕹 Controls

| Nintendo Switch Button | Action |
| :--- | :--- |
| **Left Stick / D-Pad** | Character Movement |
| **B** | Shoot / Confirm |
| **A** | Bomb / Cancel |
| **L / ZL** | Focus (Precision Slow-Motion Movement) |
| **R / ZR** | Season Release / Skip Dialogue |
| **+ (Plus)** | Pause / In-Game Menu |
| **X** | Enter (while not bound in Key Config) |
| **Y** | R key (Retry shortcut, while not bound in Key Config) |
| **− (Minus)** | Snapshot (while not bound in Key Config) |

**The same default layout in every Touhou Switch port:** B shoots, A bombs, L/ZL focuses, R/ZR skips dialogue, + pauses. These are only defaults — the in-game **Option → Key Config** can rebind them. Key Config numbers: 0 B, 1 A, 2 L/ZL, 3 R/ZR, 4 +, 5 X, 6 Y, 7 −.

---

## ⚠️ Known Issues

* Dense patterns can still slow down.
* There can be short hitches while loading or changing scenes.
* Docked play has not been tested.
* Replays recorded on Windows have not been checked for compatibility.
* The faster GPU profile uses more battery and makes the console warmer.

When reporting a bug, please attach `th16-switch.log` and `log.txt` and say which stage or pattern it was.

---

## 🛠 Building from Source

The TH16 decompilation is not in this repository: `scripts/fetch_upstream.sh` downloads it from [johnthreekay/th16](https://github.com/johnthreekay/th16) at the commit pinned in `UPSTREAM_COMMIT` (only `src/`, `port/`, licence and README) and applies `patches/switch.patch` on top.

Switch (devkitPro with devkitA64, libnx, `switch-sdl2`, `switch-mesa`, `switch-libdrm_nouveau`, `switch-freetype`, `switch-harfbuzz`, `switch-libpng`, `switch-zlib`, `switch-bzip2` and `switch-pkg-config`; CMake, Ninja, Python 3 and git):

```sh
export DEVKITPRO=/opt/devkitpro
./scripts/fetch_upstream.sh
./scripts/build_switch.sh        # build-switch/touhou16.nro
```

Host tests without game data (Linux; SDL2 development files, FreeType, Python 3 and Noto CJK, see `tests/CMakeLists.txt`):

```sh
cmake -S tests -B /tmp/th16-tests
cmake --build /tmp/th16-tests -j2
ctest --test-dir /tmp/th16-tests --output-on-failure
```

---

## 📂 How It Works

* **Decompiled game, native build:** the game code and its SDL2/OpenGL layer come from upstream; `src/switch_main.cpp` replaces upstream's `main()`, finds the game data and starts the game.
* **`patches/switch.patch`** holds the changes to upstream, including controller mapping, frame pacing and a shorter shader path for the most common sprite and bullet draws.
* **Frame pacing:** the display's vsync paces the game, with a 60 Hz timer as a fallback (`src/frame_pacing.h`).
* **System services:** `src/switch_system.cpp` loads the system font, suspends the game on the HOME menu or sleep, and requests the handheld performance profile.
* **Matching the original:** `src/switch_libc.cpp` supplies the CP932 text conversion and the float math functions the game expects.

---

## 🤝 Credits & Acknowledgments

* **ZUN / Team Shanghai Alice** — original creator and developer of the Touhou Project series.
* **[John K](https://github.com/johnthreekay/th16) and contributors** (including GreenSweet233) — the TH16 decompilation and its portable build.
* **[ExpHP](https://github.com/exphp-share/th-re-data)** and **[happyhavoc](https://github.com/happyhavoc/th06)** — reverse-engineering references the decompilation draws on.
* **Switchbrew & devkitPro Team** — the open-source `libnx` SDK and Switch toolchain.

**Licensing:** the Switch port code in this repository (`src/`, `scripts/`, `tests/`, build files) is CC0 1.0 (see `LICENSE`). The decompilation is downloaded from johnthreekay/th16 at build time and is CC0 1.0 for the contributors' own work; the game itself, the data tables and strings it reproduces from the original, and ZUN's DirectX sample adaptation are not covered ([upstream's licence notes](https://github.com/johnthreekay/th16#license)). The icon uses Touhou artwork and is not covered by this licence. The libraries built into the NRO (SDL2, Mesa, libnx, libdrm_nouveau, FreeType, HarfBuzz, libpng, zlib and bzip2) keep their own licences (see `third-party/`).
