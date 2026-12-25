# Bulls & Cows

A polished desktop version of the classic **Bulls and Cows / Mastermind** number-guessing game,
written in C++20 with SDL2. Dark, neon-accented interface, smooth animations, procedural sound
effects, and a lot of difficulty options. Runs on **Linux** and **Windows**.

The computer picks a secret code of digits `0-9`. You guess; after every guess you learn

| Marker | Meaning |
|---|---|
| green dot | right digit in the **right place** (a "bull") |
| amber ring | right digit in the **wrong place** (a "cow") |
| grey dash | digit **not in the code** |

Markers use shapes as well as colours, so the game stays readable for colour-blind players.

Nothing is ever saved: no accounts, no files, no database. Settings and statistics reset when the
program closes.

## Features

* **Customisable rules** - code length 2-10 digits, repeated digits on/off, maximum attempts (1-50) or
  **unlimited attempts**, optional countdown timer, strict/loose guess validation, allow/forbid
  re-submitting an earlier guess.
* **Feedback levels** - *Full* (every digit marked), *Counts only* (totals), *Minimal* (only the
  number in the right place).
* **Presets** - Easy, Classic, Hard, Expert.
* **Hints** (optional) - reveal true facts about the code; configurable amount per game.
* **Two history views** - a clean table, or cards with coloured digit tiles (switch any time with `Tab`).
* **Gameplay HUD** - attempts left, guess count, timer, hints left, live input validation, keypad for mouse play.
* **Session history and statistics** - wins, losses, win rate, average attempts, best result, streaks,
  per-game history list and a "guesses per win" chart.
* **Optional sound and animations** - procedurally synthesised sounds (no audio files), volume slider,
  tile flips, screen transitions, confetti. Both can be switched off.
* **Win and loss screens** that always reveal the secret code; Play again / Review board / Settings / Main menu.
* **Window management** - freely resizable, fullscreen (`F11` or `Alt+Enter`), the UI scales to any size
  or DPI; keyboard and mouse support everywhere.

The secret code is never exposed by the game object until the game has ended (`Game::secret()` returns
nothing while playing), so a UI bug cannot leak it.

## Controls

| Key | Action |
|---|---|
| `0-9` / keypad | enter a digit |
| `Backspace` / `Delete` | remove digit |
| `Left` / `Right` | move between digit slots |
| `Enter` | submit guess |
| `H` | reveal a hint |
| `Tab` | switch table / cards history (menus: move focus) |
| `Up` / `Down`, `Space` | menu navigation and activation |
| `Esc` | pause / go back |
| `F11`, `Alt+Enter` | toggle fullscreen |
| Mouse wheel | scroll history, settings |

Run `bullscows --size 1600x900` to choose the initial window size.

## Building

The only dependencies are **SDL2** and **SDL2_ttf**. Fonts (Noto Sans, Hack - both under free licences, see
`assets/fonts`) are compiled into the executable, so the game ships as a single binary and needs no
asset folder. If SDL2/SDL2_ttf are not installed, CMake can download and build them for you
(`-DBC_FETCH_DEPS=ON`, the default; needs internet access).

Requirements: a C++20 compiler (GCC 10+, Clang 12+, MSVC 2019 16.11+), CMake 3.16+.

### Linux

Install dependencies:

```bash
# Debian / Ubuntu
sudo apt install build-essential cmake libsdl2-dev libsdl2-ttf-dev
# Fedora
sudo dnf install gcc-c++ cmake SDL2-devel SDL2_ttf-devel
# Arch
sudo pacman -S base-devel cmake sdl2 sdl2_ttf
```

Build and run:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/bullscows
```

Optional: `sudo cmake --install build` installs the binary to `/usr/local/bin`.

### Windows

**Visual Studio 2019/2022 (recommended)** - from a *Developer PowerShell*. SDL2 is downloaded automatically:

```powershell
cmake -S . -B build
cmake --build build --config Release
.\build\Release\bullscows.exe
```

The post-build step copies `SDL2.dll` and `SDL2_ttf.dll` next to the executable. To use packages you
already have, install them with [vcpkg](https://vcpkg.io) (`vcpkg install sdl2 sdl2-ttf`) and add
`-DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake`; the build then skips the download.

**MSYS2 / MinGW-w64** (UCRT64 shell):

```bash
pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-SDL2 mingw-w64-ucrt-x86_64-SDL2_ttf
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build
./build/bullscows.exe
```

**Cross-compiling from Linux** with MinGW-w64:

```bash
cmake -S . -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-x86_64.cmake -DBC_BUILD_TESTS=OFF
cmake --build build-win -j
```

### CMake options

| Option | Default | Meaning |
|---|---|---|
| `BC_BUILD_TESTS` | `ON` | build `core_tests` and `ui_smoke` |
| `BC_FETCH_DEPS` | `ON` | download SDL2/SDL2_ttf if they are not installed |
| `BC_WARNINGS_AS_ERRORS` | `OFF` | `-Werror` / `/WX` |

## Tests

```bash
ctest --test-dir build --output-on-failure
```

* `core_tests` - ~44,000 checks of the pure game logic: scoring with repeated digits, code generation
  (every length, with/without repeats), guess validation, attempt limits, unlimited mode, win/loss, timer,
  hints (always true, never repeated), statistics, presets.
* `ui_smoke` - runs the **real application headlessly** (SDL dummy video driver + software renderer),
  feeding it synthetic keyboard and mouse events. It plays complete games (win, loss, time-out,
  unlimited), covers 2-10 digit codes with and without repeats, every feedback mode, the pause overlay,
  menus, hints/sound/animation switches, resizing from 640x480 to 2560x1080 and fullscreen toggling.
  Pass a directory (`ui_smoke out/`) to also write BMP screenshots of every screen.

## Project layout

```
CMakeLists.txt, cmake/        build configuration, font embedding script, MinGW toolchain file
assets/fonts/                 subsetted Noto Sans + Hack (embedded into the binary) and their licences
src/core/                     game logic - no SDL, no GUI
    Settings.*                rules, options, presets
    Code.*                    scoring, secret generation, guess validation
    Game.*                    one round, hints, timer, session statistics
src/audio/Audio.*             tiny synthesiser/mixer for the sound effects
src/ui/                       immediate-mode GUI toolkit on top of SDL_Renderer
    Gfx.*                     rounded rects, glow, gradients, text cache, design-unit scaling
    Ui.*                      input, focus handling, buttons/toggles/steppers/sliders
    Widgets.*, Backdrop.*     digit tiles, markers, animated background, confetti
    screens/                  Menu, Settings, Game, Result, Stats, Help
src/App.*, src/main.cpp       window, main loop, screen transitions, shared state
tests/                        core_tests.cpp, ui_smoke.cpp
```

Design notes: the window maps to a canvas of at least 1280x800 *design units* that is scaled
uniformly, so every layout works from 640x480 up to ultrawide/4K and on high-DPI displays. Game logic
(`bc_core`) has no dependency on SDL and is tested independently of the GUI.

## Troubleshooting

* *No sound* - the sound switch in Settings shows "No audio device available" when SDL cannot open one.
* *Black or slow window in a VM* - SDL falls back to its software renderer automatically; setting
  `SDL_RENDER_DRIVER=software` forces it.
* *Fullscreen* - uses the desktop resolution ("borderless fullscreen"), so alt-tabbing is instant.
