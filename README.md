time for more claude slop o algo

# Alter Echo for Linux and or Windows

**A static recompilation of Alter Echo (Outrage Games / THQ, Xbox, 2003) that
runs natively on PC.**

The game's own Xbox program is translated to C and compiled for the PC. The
console's hardware -- graphics chip, sound processor, controller, kernel -- is
reimplemented by the [xboxrecomp](https://github.com/sp00nznet/xboxrecomp)
toolkit; this project uses [a fork of it](https://github.com/WNBDEV/xboxrecomp)
that adds a Direct3D 11 graphics backend and the fixes this game needed. It is
not an emulator: the game's code runs as ordinary PC code.

> [!IMPORTANT]
> **No game files are included.** You need your own copy of the North American
> (NTSC) Xbox release, as a disc image or its extracted files. Setup checks that
> it is exactly that release before building anything.

| | |
|---|---|
| **Status** | Playable start to finish (played through on Linux) |
| **Frame rate** | 60 fps, as on the console; the heaviest moments can dip (see [Known limits](#known-limits)) |
| **Picture** | 2x the original resolution by default (1280x960), up to 4x; widescreen by default, or the console's 4:3 with black bars with `widescreen = 0` |
| **Input** | Xbox 360-compatible controller with rumble, or keyboard and mouse |
| **Platforms** | Linux · Windows 10/11 (experimental, untested on a real PC) |

## Contents

- [Requirements](#requirements)
- [Installing on Windows (experimental)](#installing-on-windows-experimental)
- [Installing on Linux](#installing-on-linux)
- [Updating](#updating)
- [Playing](#playing)
- [Controls](#controls)
- [Settings](#settings)
- [Extras (not part of the original game)](#extras-not-part-of-the-original-game)
- [Troubleshooting](#troubleshooting)
- [Reporting a problem](#reporting-a-problem)
- [Known limits](#known-limits)
- [For testers and developers](#for-testers-and-developers)
- [How it works](#how-it-works)
- [Credits and license](#credits-and-license)

## Requirements

### Hardware

The game itself is light on the graphics card and leans on single-core CPU
speed. Only one machine has been measured (i7-4790K, GTX 960, 16 GB), so the
minimum column is an estimate scaled from it.

| | Minimum (estimated) | Recommended |
|---|---|---|
| **CPU** | 4 threads, per-core speed of a 3rd/4th-generation Core i5 at ~3.5 GHz or a first-generation Ryzen: mostly 60 fps, heavy moments around 30 | Faster per core than an i7-4790K (roughly Intel 8th generation or Ryzen 3000 and newer): steady 60 fps |
| **Graphics** | **Windows:** any Direct3D 11 graphics card. **Linux:** a GPU with **Vulkan 1.3** drivers, which current DXVK requires: NVIDIA GTX 900 series or newer, AMD Radeon HD 7000 / R7 / R9 or newer on Mesa, Intel 6th-generation (Skylake) graphics or newer | Same; any of these handles 2x resolution or more |
| **Memory** | 4 GB (needed while building; the game uses well under 1 GB) | 8 GB (faster builds) |
| **Disk** | 5 GB (about 3 GB of game files and 2 GB of build) | 5 GB |

On Linux, older graphics cards such as NVIDIA's GTX 600/700 series and Intel's
4th/5th generation graphics lack Vulkan 1.3 and are not supported. On weak
integrated graphics, set `resolution_scale = 1` (the original 640x480).

### Software

| | Windows | Linux |
|---|---|---|
| **To install** | Nothing: the installer downloads its own build tools (about 270 MB) | The installer installs the build tools you lack with your package manager, after asking |
| **To play** | Windows 10 or 11 | A Vulkan driver (your graphics driver's usual one) |

The installers carry this project and the xboxrecomp toolkit at the version it
needs. Building [from the source code](#from-the-source-code) instead needs the
tools listed there.

## Installing on Windows (experimental)

> [!WARNING]
> **Not yet tested on a real Windows PC.** The installer and the game it builds
> have been run under Wine, but nobody has installed it on Windows itself yet.
> If you try it, please [report](#reporting-a-problem) how it went, whether it
> worked or not.

1. **Download `AlterEchoInstaller.zip`** from the
   [Releases page](https://github.com/WNBDEV/alter-echo-recomp/releases) and
   unzip it: right-click it and choose **Extract All**.
2. **Run `Install Alter Echo`** from the unzipped folder. Windows may warn you,
   because it came from the internet: click **Run**, or **More info** and then
   **Run anyway**. It is a short script you can open in Notepad, and the only
   programs in the download are Python's own, which are signed.
3. **Choose an install folder and your disc image** (or the folder of
   extracted game files) when it asks.
4. **Wait while it builds** (15-30 minutes; a console window shows the
   progress). It downloads the build tools first -- WinLibs' MinGW-w64 GCC,
   with CMake and Ninja, about 270 MB, and the capstone disassembler -- and
   checks each against a pinned checksum. Then it checks your copy is the
   supported release, translates the game's code and compiles it. Everything
   goes into the install folder; `install.log` there keeps the whole output.
5. **Play:** start **Alter Echo** from the Start Menu.

Settings, logs and saves are in `alter-echo-recomp\` inside the install
folder. To uninstall, delete the install folder and the Start Menu shortcut.

## Installing on Linux

The game is built as a native Linux program.

1. **Download `AlterEchoInstaller.sh`** from the
   [Releases page](https://github.com/WNBDEV/alter-echo-recomp/releases).
2. **Run it in a terminal** (double-clicking a script usually opens it in an
   editor instead):

   ```bash
   bash AlterEchoInstaller.sh
   ```

3. **Give it your disc image** (or the folder of extracted game files) and an
   install folder when it asks. Dragging the file into the terminal window
   works; the default folder is `~/Games/Alter Echo`.
4. **Let it install the build tools you lack.** It lists them and asks before
   running your package manager (pacman, apt, dnf or zypper) with `sudo`.
5. **Wait while it builds** (about 12 minutes on a 2014 quad-core, less with
   more cores), then start **Alter Echo** from
   your applications menu.

`--iso <path> --dir <folder>` skips the questions, `--yes` installs the
packages without asking and `--no-menu` leaves the applications menu alone.
`install.log` in the install folder keeps the whole output. To uninstall,
delete the folder and `~/.local/share/applications/alter-echo.desktop`.

### From the source code

```bash
git clone https://github.com/WNBDEV/alter-echo-recomp.git
cd alter-echo-recomp
./setup-linux.sh "/path/to/Alter Echo (USA).iso"   # or the folder of extracted game files
./run-linux.sh
```

This needs python3, git, gcc, cmake, ninja, pkg-config, curl, and the SDL2,
libepoxy and OpenSSL development files. `setup-linux.sh` takes 10-20 minutes.
It:

1. fetches (or checks) the xboxrecomp toolkit next to this folder
   (`../xboxrecomp`) and sets up a small Python environment in `.venv` (this
   needs an internet connection);
2. checks your copy of the game is the supported release;
3. unpacks the disc image into `game-files/` (about 3 GB), if you gave it one;
4. extracts the game's code modules and translates all of the game's code to C;
5. fetches DXVK Native and the vkd3d shader compiler into `build-linux/deps`
   (nothing is installed system-wide) and compiles.

vkd3d is fetched automatically on Arch-based systems. Elsewhere, install your
distribution's package first: `libvkd3d-utils1` on Debian/Ubuntu,
`vkd3d-utils` on Fedora. Without it the game still runs, but draws with a
software renderer that is far slower.

- `JOBS=2 ./setup-linux.sh <copy>` compiles two files at a time: faster, if you
  have 8 GB of RAM or more.
- `./setup-linux.sh` without the argument reuses the code translated earlier
  and only compiles.

Window, sound and controller go through SDL2; graphics go through the game's
Direct3D 11 renderer on DXVK Native, which runs it on Vulkan.

> [!NOTE]
> The translated C code is generated from your copy of the game. Keep it to
> yourself: it is the game's code in another form.

## Updating

- **Installed with an installer:** run the newer installer and choose the same
  folder. The game files, saves and `settings.ini` stay. Most updates change
  only the game's runtime, and take a few minutes: the installer copies in only
  the files that changed, keeps the game's translated code and compiles only
  what changed. An update that changes the translator translates the game
  again (a few minutes) and compiles only the translated files that came out
  different. On Windows, the first update of an install made by
  1.1.0 or earlier builds everything once. On Linux, the 1.1.0 installer could
  leave the previous version's runtime in place when updating (no widescreen,
  no crash fix); running 1.1.1 or later over that install repairs it in about
  a minute.
- **From the source code:**

  ```bash
  git pull
  ./setup-linux.sh "/path/to/your/copy"
  ```

  Setup keeps the translated code if nothing it depends on changed, and
  compiles what did. If the toolkit next door is older than the version this
  project needs, setup stops and prints the command that updates it.

## Playing

Start **Alter Echo** from the Start Menu (Windows) or your applications menu
(the Linux installer). From the project folder: **`run.bat`** on Windows,
`./run-linux.sh` on Linux. The first run creates `settings.ini` from
`settings.example.ini`.

| Key | What it does |
|---|---|
| **Alt+Enter** or **F11** | Toggle fullscreen |
| **F1** | Show or hide the frame counter |
| **F2** | Switch between 60 fps and a steady 30 (the game keeps its speed either way) |
| **Click in the window** | Capture the mouse for camera control |
| **Alt+Tab** | Release the mouse |
| **Alt+F4** or the window's close button | Quit the program |

The pause menu's **Quit** only leaves the level for the main menu; save first,
then close the window to exit.

**Saves** are kept where the console keeps them: the `UDATA/` folder inside
your game folder. Both builds use the same saves.

## Controls

A controller and the keyboard and mouse work at the same time. Set
`input = controller` or `input = keyboard` in `settings.ini` to use only one.

| Keyboard and mouse | Controller | In Alter Echo |
|---|---|---|
| W A S D | Left stick | Move |
| Mouse (or I J K L) | Right stick | Camera |
| Space | A | Jump, roll; select in menus |
| Left click | X | Attack (sword combos) |
| Right click | Y | Jump attack in the air, grenade |
| F | B | Gun smash, roll attack; cancel in menus |
| Shift | Left stick click | Block while held; Shift+Space rolls |
| C | White | Block |
| Q / E | Left / right trigger | Change form: sword, stealth, gun / the other way round |
| Mouse wheel, Tab | Black | Next gun |
| Middle click, R | Right stick click | Time dilation |
| Enter, Escape | START | Pause; "Done" in the Options menu |
| Backspace | BACK | |
| Arrow keys | D-pad | Menus; picking targets in time dilation |

Good to know:

- **On-screen prompts show controller buttons.** (A) is Space, (B) is F, START
  is Enter or Escape.
- **In the Options menu, B leaves without keeping changes;** START keeps them.
  Settings with choices (Vibration, Pitch Axis) change with left/right, not A.
- **In time dilation, W A S D pick targets too,** as the arrow keys and d-pad
  do. Outside time dilation the d-pad switches targets in a fight, so W A S D
  only do this while time dilation is running.
- **The camera turns and tilts the way you push** the right stick or move the
  mouse. On the Xbox it went the other way (push right, the view turned left;
  push up, it tilted down); `camera_flip_x = 0` and `camera_flip_y = 0` bring
  that back.
- **The mouse acts as the right stick:** moving it faster tilts the stick
  further. A very fast flick turns no faster than the stick pushed all the way.
- **Every key can be rebound** in `settings.ini` (see [Settings](#settings)).

## Settings

All settings live in `settings.ini`. For a one-off change, the game also
accepts the underlying `RECOMP_*` variables, which win over the file: for
example `RECOMP_SCALE=1 ./run-linux.sh` runs once at the original resolution
(on Windows, `set RECOMP_SCALE=1` in a Command Prompt, then `run.bat` from that
prompt). Each variable's name is in `run-linux.sh`.

### Picture

| Setting | Default | What it does |
|---|---|---|
| `resolution_scale` | `2` | Render resolution: `1` = 640x480 (the console), `2` = 1280x960, `3` = 1920x1440, `4` = 2560x1920 |
| `fullscreen` | `0` | `1` starts fullscreen (Alt+Enter or F11 toggles either way) |
| `texture_filtering` | `16` | `0` = top texture level only (distant surfaces shimmer), `1` = mipmaps as the game asks, `2`/`4`/`8`/`16` = plus anisotropic filtering, sharper floors and walls seen at an angle |
| `sharpen` | `0` | `0` (off) to `1` (strongest). The game's textures were made for a 480i TV; `0.3`-`0.5` suits 2x |
| `widescreen` | `1` | `1` fills a wide screen or window (16:9, 16:10, up to 21:9) with a wider view instead of black bars. The HUD, menus and text keep their shape in the middle of the screen; movies keep theirs, and the letterboxed opening and ending zoom to fill it |
| `show_fps` | `0` | `1` shows the frame counter from the start (F1 toggles it) |

### Controller, keyboard and mouse

| Setting | Default | What it does |
|---|---|---|
| `rumble` | `1` | Controller vibration |
| `input` | `auto` | `auto` = controller, keyboard and mouse together; `controller` = controller only; `keyboard` = keyboard and mouse only |
| `mouse_sensitivity` | `1.0` | How fast the mouse turns the camera; `0` turns mouse look off |
| `mouse_invert_y` | `0` | `1` makes the mouse alone tilt the other way |
| `camera_flip_x` | `1` | `1` = the camera turns the way you push; `0` = the console's way |
| `camera_flip_y` | `1` | `1` = the camera tilts the way you push; `0` = the console's way |
| `mouse_deadzone` | `0.40` | Where the smallest mouse movement starts on the stick (the game ignores the first 40% of stick travel). Lower it if small movements do nothing, raise it if the camera jumps when you barely move |

### Key bindings

Each `bind_` setting lists the keys that press one controller control, for
example `bind_a = Space, Enter`. Use `none` for no key.

| Setting | Default | Setting | Default |
|---|---|---|---|
| `bind_move_up` | `W` | `bind_lt` | `Q` |
| `bind_move_down` | `S` | `bind_rt` | `E` |
| `bind_move_left` | `A` | `bind_black` | `WheelUp, WheelDown, Tab` |
| `bind_move_right` | `D` | `bind_white` | `C` |
| `bind_look_up` | `I` | `bind_lstick_click` | `Shift` |
| `bind_look_down` | `K` | `bind_rstick_click` | `MouseMiddle, R` |
| `bind_look_left` | `J` | `bind_start` | `Enter, Escape` |
| `bind_look_right` | `L` | `bind_back` | `Backspace` |
| `bind_a` | `Space` | `bind_dpad_up` | `Up` |
| `bind_b` | `F` | `bind_dpad_down` | `Down` |
| `bind_x` | `MouseLeft` | `bind_dpad_left` | `Left` |
| `bind_y` | `MouseRight` | `bind_dpad_right` | `Right` |

Key names: `A`-`Z`, `0`-`9`, `F3`-`F10`, `F12`, `Space`, `Enter`, `Escape`,
`Tab`, `Backspace`, `Shift`, `Ctrl`, `Alt`, `CapsLock`, `Up`, `Down`, `Left`,
`Right`, `Insert`, `Delete`, `Home`, `End`, `PageUp`, `PageDown`,
`Numpad0`-`Numpad9`, `Minus`, `Equals`, `LeftBracket`, `RightBracket`,
`Semicolon`, `Apostrophe`, `Comma`, `Period`, `Slash`, `Backslash`, `Grave`,
`MouseLeft`, `MouseRight`, `MouseMiddle`, `Mouse4`, `Mouse5`, `WheelUp`,
`WheelDown`. F1, F2 and F11 are taken by the window.

### Advanced

| Setting | Default | What it does |
|---|---|---|
| `direct_render_targets` | `1` | Set to `0` only if a glow, sky or water effect looks broken |

## Extras (not part of the original game)

Extras add gameplay that Alter Echo never had. Each one starts from its own
menu entry, so the game plays exactly as the original unless you pick it.

### New Game+

Once you have a save from the game's last area, **New Game Plus** appears in
the main menu, under Load Game. It opens the Load Game screen: pick a save,
and a new campaign starts with that save's money. It skips the tutorial and
starts where Paavo strips Nevin of his forms, at the end of the prologue. You keep every upgrade you paid for: your
sword, your guns and your health and time dilation upgrades from the start,
and the gun and stealth forms' upgrades as soon as the story gives you each
form again. The save you picked is left alone. You save as usual, into a slot
you choose.

**Every hit on Nevin is harder, and more so each time round.** Finish a New
Game Plus campaign (pick a save from the game's last area) and the next one is
a tier higher, from New Game Plus 1 up to 9. "New Game Plus" and the tier show
on screen as a campaign starts and each time you load one of its saves, so you
can tell those saves from normal ones. Enemies keep their health; only the damage you take goes up,
by 2x, 2.5x, 3x, 3.5x, 4.5x, 5.5x, 6.5x, 8x and 10x for tiers 1 to 9. With
your armour, tier 1 hits as hard as a first playthrough; at tier 9 a heavy hit
takes half your health. No single hit takes more than half your health unless
it already did in the original game.

New Game+ remembers its saves and their tier in `new_game_plus.txt` next to
`settings.ini`. Deleting that file makes those saves ordinary ones again.

### Survival mode

**Survival** in the main menu starts a fight that only ends when Nevin dies,
in the round arena of the first Paavo Echo fight. Nevin has every upgrade from
the start: both forms, the best sword, every gun, and all the health and time
dilation upgrades.

The enemies come in waves, and every kind in the game turns up:

- **Waves 1 to 9** bring in the ordinary enemies, a new one or two each time,
  from Plastids to Mimics.
- **Wave 10** is the first boss, a Paavo Echo. **Wave 15** is Gherran.
- **Waves 11 to 14** bring in the elites.
- **After that** each wave is a new mix of everything, bigger and tougher as
  it goes on, and every fifth wave has a boss: two at once from wave 20 on,
  except every third time, which is Gherran alone.

Clearing a wave gives some health back, more after a boss. Falling off the
arena costs a quarter of it. When Nevin dies, the screen shows the wave you
reached and the game goes back to the main menu. Nothing is saved, and your
saves are not touched.

A level in the game only holds the enemies its own story needs, so setup makes
one with all of them from your own copy: `TDATA/Survival.clf` in the game
folder, 59 MB. Your game's files are only read. If the file is missing,
survival still runs, with the three kinds of enemy the arena has.

## Troubleshooting

**The mouse doesn't move the camera.** Click inside the game window to capture
the mouse. Check that `mouse_sensitivity` is above `0` and `input` is not
`controller`.

**The controller isn't detected (Linux).** Turn it on or plug it in; it
is picked up within a second, even mid-game. The log shows
`[INPUT] pad 1: <name>` when it is found.

**The game runs at about 20 fps on Linux.** On Wayland, a window that is covered
by other windows can be slowed down by the desktop. Keep it visible, or start
with `SDL_VIDEODRIVER=x11 ./run-linux.sh`.

**The game is very slow everywhere on Linux.** The graphics libraries are
missing and the game fell back to its software renderer. Rerun
`./setup-linux.sh` and check its messages about DXVK Native and vkd3d.

**`settings.ini: unknown setting '...' (ignored)`.** A setting name is
misspelled; compare it with `settings.example.ini`.

**Nothing happens on Windows.** Look in `logs\` for the newest
`run-<date>-<time>.txt` and [report it](#reporting-a-problem): Windows support
is new and every report helps.

**An antivirus flags the Windows installer.** Check that the SHA-256 of
`AlterEchoInstaller.zip` matches the one in the release notes
(`certutil -hashfile AlterEchoInstaller.zip SHA256`). If it doesn't, delete the
file. If it does, it is the file published here, and please
[report](#reporting-a-problem) which antivirus it was. Up to 1.2.0 the
installer was an unsigned `.exe`, which several scanners took for malware.

**The installer stopped.** `install.log` in the install folder has everything
it printed; the last lines say why. [Report it](#reporting-a-problem) with
that file attached.

## Reporting a problem

Every launch writes a log to `logs/` (`run-<date>-<time>.txt` on Windows,
`native-<date>-<time>.txt` on Linux). On Linux the launcher prints its name
when the game closes; the newest ten are kept.

For a crash, a freeze, a slowdown or a sound problem:

1. Note when it happened and what was going on: the area, a fight, a video,
   how long you had been playing.
2. Zip that log (your file manager's Compress, or
   `zip report.zip logs/native-<date>-<time>.txt`) and attach it to an issue on the project page, with
   what you saw.
3. If it happens in one place, add a save from just before: saves are the
   folders under `UDATA/` in your game folder.

The log starts with the system it ran on (CPU, RAM, graphics card and driver,
OS) and your settings, so you don't need to list them. It contains no names,
except your account's user name where it is part of a file path
(`/home/<name>/...` or `C:\Users\<name>\...`).

Along the way it records the frame rate every ten seconds, any frame that took
25 ms or more and why, the sound cutting out, memory running short, and the
files the game opened.

## Known limits

- **Frame drops in the heaviest moments.** Sword combos landing many hits
  (Fatal Flurry), form swaps and big explosions can still drop below 60 fps,
  and a few areas dip to about 50 at moments (L07_A2a, L06_A9, the ending).
  In those moments the game's own code and the port's graphics thread wait
  for each other: about once a frame the game waits until every drawing
  command it has sent has been carried out. Both run on the CPU, so a faster
  CPU helps. Since 1.2.0 a big fight misses 60 fps about half as often.
- **60 fps is the cap,** as on the console; the game is built around it.
- **Windows support is experimental:** it has not been run on a real Windows
  PC yet.
- **The pause menu's Pitch Axis option** changes only one special camera mode,
  not the normal camera; this is how the original game behaves. Use
  `camera_flip_y` instead.
- **The sound is the console's dry mix.** The game uses no reverb or effects.
- **Widescreen** is done in the graphics, not the game: the game still
  decides what to draw from its 4:3 view, so something at the edge of a wide
  screen could appear a moment late (not seen in testing). The picture is the
  console's width stretched, so it is a little softer side to side; a higher
  `resolution_scale` helps. Some screen effects (the pickup ripple, flashes)
  show their own edges along the sides of the screen, which a 2003 TV hid.
  `widescreen = 0` gives the console's 4:3.
- **Cutscene close-ups look soft at 2x.** Edges render at full resolution, but
  the textures are the originals, made for a 480i TV, and the cutscene camera
  magnifies them. `sharpen = 0.3` or so helps.

## For testers and developers

### Starting at any level

The game kept its developers' command line, and `RECOMP_ARGS` hands it one:

```bash
RECOMP_ARGS="L05_A1 -bypass" ./run-linux.sh    # straight into area L05_A1, no menus
```

- Area names are the files in your game folder's `ODB Data/ODB MEDIA/clf`
  (`L00_A1` to `L09_A9`).
- Without `-bypass`, the game starts normally and the main menu's Start Game
  goes to the named area instead of the first one.
- The game's other switches pass through too (`-nomovies`, `-noai`,
  `-allowskip`, ...; the full list is in `src/game_args.c`).
- An area started this way has none of a real playthrough's progress, and
  Nevin may not take control (START opens the pause menu, the sticks move
  nothing). Load a save for anything that needs playing.

`tools/level_sweep.sh` uses this to boot every area in turn and report how each
one does (with the Wine build, below).

### More

- **Runtime switches:** every `RECOMP_*` environment variable (rendering,
  audio, input, diagnostics) is listed in the toolkit's README.
- **Where a frame's time goes:** `RECOMP_FRAME_STATS=1` logs every ten
  seconds the frame times (average and percentiles), the game thread's CPU
  time and what it waited on, and the GPU thread's CPU, idle and pacing time.
  `RECOMP_TRACE=trace.json` also records a few seconds of both threads as a
  timeline that opens in [ui.perfetto.dev](https://ui.perfetto.dev); the
  toolkit's README has the details.
- **Regenerating the C code:** `tools/regen_modules.sh` reruns the whole
  translation pipeline. Every setup and both installers run
  `tools/setup_game.py`, which holds it.
- **The Wine build:** `setup.sh`, `build.sh` and `run.sh` build the Windows
  version on Linux and run it under Wine with DXVK, as development and testing
  do; [DEVLOG.md](DEVLOG.md) covers them.
- **Development log:** [DEVLOG.md](DEVLOG.md) is the full history of the port:
  how each problem was found and fixed, with every fix numbered.
- **After-action report:** [AFTER-ACTION-REPORT.md](AFTER-ACTION-REPORT.md)
  draws the lessons out of it: what went right and wrong, where the time
  goes, and dos and don'ts for anyone recompiling a game the same way.

## How it works

1. **Translation.** Setup reads the game's Xbox executable (`default.xbe`),
   disassembles it and translates every function to C. Alter Echo also loads
   about 300 small code modules (enemy and object scripts) from its data
   files at run time; these are extracted and translated ahead of time too.
2. **Hardware.** The toolkit reimplements what the game expects of the Xbox:
   the kernel's services, memory layout, the controller over USB, the audio
   processor, and the NV2A graphics chip. Graphics commands are turned into
   Direct3D 11 draws, which Windows runs directly and DXVK Native runs on
   Vulkan on Linux.
3. **The result** is an ordinary program: a Windows `.exe` or a native Linux
   executable.

## Credits and license

- The [xboxrecomp](https://github.com/sp00nznet/xboxrecomp) toolkit by sp00nz
  and its contributors, MIT licensed. This project builds on
  [a fork](https://github.com/WNBDEV/xboxrecomp) of it.
- DXVK, vkd3d, SDL2, WinLibs' MinGW-w64 GCC, Python and capstone,
  fetched or used under their own licenses.
- This project's own code is MIT licensed (see [LICENSE](LICENSE)).

Alter Echo is a trademark of its respective owner. This project is not
affiliated with or endorsed by the game's developer or publisher, and
includes none of the game's files.
