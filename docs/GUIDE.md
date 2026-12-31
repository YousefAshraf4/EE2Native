# How to use EE2Native

This guide takes you from a PlayStation 2 disc image to a program that runs on your PC, then shows how to read and change the game's code.

EE2Native is a command line tool for now. You type a command, it does one step and tells you what happened. A window for the same steps is being made.

- [1. Install it](#1-install-it)
- [2. Make your first port](#2-make-your-first-port)
- [3. When the port does not work yet](#3-when-the-port-does-not-work-yet)
- [4. Read the game's code](#4-read-the-games-code)
- [5. Change the game](#5-change-the-game)
- [6. Pack the port](#6-pack-the-port)
- [Controls](#controls)
- [All commands](#all-commands)
- [What to expect](#what-to-expect)

## 1. Install it

You need Python 3.9 or newer, Git, CMake 3.21 or newer, a C++ compiler and about 2 GB of free disk space.

**Windows 10 or 11.** Open PowerShell and run:

```
winget install Python.Python.3.13
winget install Git.Git
winget install Kitware.CMake
winget install Microsoft.VisualStudio.2022.BuildTools --override "--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
```

Close PowerShell and open it again afterwards, so that it finds the new programs.

**Ubuntu, Debian or Linux Mint.** Open a terminal and run:

```
sudo apt install python3 python3-pip git cmake g++ ninja-build libgl-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev pkg-config libavcodec-dev libavformat-dev libavutil-dev libswresample-dev libswscale-dev
```

**Then, on any system,** download EE2Native and prepare it:

```
git clone https://github.com/YousefAshraf4/EE2Native.git
cd EE2Native
python ee2native.py doctor
python ee2native.py setup
```

`doctor` lists what your computer has. If something is missing, it shows the command that installs it. `setup` builds the recompiler and installs the decompiler. It takes a few minutes and you do it once.

> On Linux and macOS, type `python3` where this guide says `python`.

Without Git you can also press **Code**, then **Download ZIP** on the GitHub page and unpack it. The setup itself still needs Git.

## 2. Make your first port

You need an image of a disc you own, as an `.iso` file. The `.bin` file of a CD game works too. Unpack `.chd`, `.cso`, `.zip` and `.7z` files first.

**Create the project and build it:**

```
python ee2native.py new "C:\Games\My Game.iso" --name "My Game" --make
```

This copies the files from the disc, finds the game's main program and its functions, translates them to C++ and compiles the result. The first build also compiles the PS2 runtime, so it takes longer than later ones. A large game can take a long time.

The last line shows the project's short name, here `my-game`. Every other command uses that name. `python ee2native.py list` shows it again.

You can also give `new` a folder with the disc's files, or a single PS2 program (`.elf`).

**Run it:**

```
python ee2native.py run my-game
```

**Let the tool look for fixes:**

```
python ee2native.py autofix my-game
```

`autofix` runs the port for 20 seconds at a time, reads what went wrong, applies a fix that is safe to try and starts again, up to 12 times. It stops when the port shows a picture or when it has no more fixes to try. It takes a fix back if it did not help.

This is what the cube example of the free PS2 development kit looks like as a PC program after `autofix`:

![A blue cube face on a black background](cube.png)

## 3. When the port does not work yet

Most games need work before they play. After each run, the tool lists the problems it found.

| The tool says | What it means | What to do |
| --- | --- | --- |
| Code at 0x… was not translated | The recompiler missed a place where the game jumps to. | `fix my-game entry 0x…`, then `make my-game` |
| The port waits in *function* | The game waits for something that does not answer. | `fix my-game ret0 0x…` skips that function |
| *Name* is not supported yet | The game calls a PS2 library function that the engine does not have. | `fix my-game ret0 0x…` answers 0, `ret1` answers 1 |
| Jump out of the program | The game loads more code from the disc, or an earlier problem left a bad pointer. | Look at the other problems first |
| No answer from sound/input processor service | The game talks to the PS2's second processor and gets no reply. | Skip the function that asks, if the port waits there |
| The game reads the disc directly | It needs the whole disc image. | Create the project from the `.iso`, not from a folder |

There are five kinds of fix:

| Fix | Effect |
| --- | --- |
| `ret0` | The function does nothing and answers 0. |
| `ret1` | The function does nothing and answers 1. |
| `reta0` | The function does nothing and answers its first argument. |
| `bind` | The engine's own version of a PS2 library function runs instead. Give its name: `fix my-game bind 0x0010D700 sceCdRead` |
| `entry` | The recompiler treats the address as a place where code starts. Run `make` afterwards. |

All except `entry` work the next time the port starts, without a new build.

If the game has no names for its functions, import them from [Ghidra](https://ghidra-sre.org/). Run the script `ExportPS2Functions.java` from the `engine` folder there, then:

```
python ee2native.py map my-game functions.csv
python ee2native.py make my-game
```

## 4. Read the game's code

```
python ee2native.py functions my-game              # every function: address, size, name
python ee2native.py functions my-game draw         # only names with "draw"
python ee2native.py strings my-game "game over"    # text, and the functions that use it
python ee2native.py callers my-game 0x00100310     # what calls this function
python ee2native.py c my-game 0x00100310           # the function as C
python ee2native.py asm my-game 0x00100310         # the function as assembly
```

Text is a good place to start. Search for a word you see in the game, look at the function that uses it, and follow its callers from there.

When you know what a function does, give it a name:

```
python ee2native.py rename my-game 0x00100310 drawCube
```

The name then shows in every command, and after the next `make` in the translated C++ code too.

To get C and assembly files of every function at once:

```
python ee2native.py decompile my-game
```

The files are in `workspace/projects/my-game/decompiled`. The C code is there to read and to learn from. The port itself is built from the C++ files in `port/generated`, which follow the original instruction by instruction.

## 5. Change the game

**PCSX2 patches.** A `.pnach` file, for example for widescreen, can be used as it is:

```
python ee2native.py pnach my-game widescreen.pnach
```

If the tool says that some patches change code, run `make` afterwards.

**Your own C++ instead of a game function:**

```
python ee2native.py replace my-game 0x00100310
```

This creates a C++ file and prints where it is. The file starts with code that runs the original, followed by the decompiled function as a comment. Change it to what you want:

```cpp
#include "ee2n.h"

EE2N_REPLACE(0x00100310, givePlayerHealth)
{
    uint32_t player = ee2n::arg(ctx, 0);                 // first argument
    ee2n::at<float>(rdram, player + 0x20) = 100.0f;      // write to the game's memory
    ee2n::giveBack(ctx, 1);                              // answer
}
```

**Your own C++ at one instruction:**

```
python ee2native.py hook my-game 0x00100324
```

```cpp
#include "ee2n.h"

EE2N_HOOK(0x00100324, jumpHigher)
{
    ctx->f[12] *= 2.0f;                                  // register $f12
}
```

Run `make` after you change your files. Only what changed is compiled again.

**Where things are,** in `workspace/projects/my-game`:

| Folder | What is in it |
| --- | --- |
| `disc` | The files from your disc. |
| `port/src` | Your code: `main.cpp`, replacements and hooks. The tool never overwrites files here. |
| `port/generated` | The translated game. It is written again by every `make`, so do not edit it. |
| `port/bin` | The finished program. |
| `cache/screen.png` | A picture of the last run. |

## 6. Pack the port

```
python ee2native.py export my-game
```

This makes a `.zip` in `workspace/projects/my-game/export` with the program and a start file (`Play.bat` on Windows, `play.sh` elsewhere). It has no files from the disc: whoever uses it copies the files of their own disc into its `disc` folder. For a copy for yourself, add `--with-disc`.

The program contains code translated from the game. Unless you own the rights to the game, keep it for yourself.

## Controls

Game controllers work as they are. On a keyboard:

| PlayStation 2 | Keyboard |
| --- | --- |
| Directional buttons | Arrow keys |
| Left stick | W A S D |
| Cross, Circle, Square, Triangle | X, C, Z, V |
| L1, R1 | Q, E |
| L2, R2 | 1, 3, or Left Shift, Right Shift, depending on the game |
| Start | Enter |
| Select | Right Shift, or Tab, depending on the game |

F11 switches to full screen. F1 opens the engine's debugger. Close the window to quit.

## All commands

`python ee2native.py <command> --help` explains each one.

| Command | What it does |
| --- | --- |
| `doctor` | Shows what this computer has and what is missing. |
| `setup` | Builds the engine and installs the decompiler. |
| `list` | Lists your projects. |
| `new <source>` | Creates a project. `--name` names it, `--make` also builds it. |
| `make <project>` | Analyses, translates and builds. |
| `run <project>` | Runs the port. `--seconds 20` stops it after 20 seconds, `--autoplay` presses Start and Cross in turn. |
| `autofix <project>` | Runs, applies fixes and repeats. `--rounds` and `--seconds` set the limits. |
| `functions`, `strings`, `callers`, `asm`, `c` | Show the game's code, see [section 4](#4-read-the-games-code). |
| `rename`, `map` | Give functions names. |
| `decompile <project>` | Writes C and assembly of every function to files. |
| `replace`, `hook` | Create a C++ file for your own code. |
| `fix <project> <kind> <address>` | Applies a fix, see [section 3](#3-when-the-port-does-not-work-yet). |
| `pnach <project> <file>` | Imports a PCSX2 patch file. |
| `export <project>` | Packs the port. |

## What to expect

EE2Native is in active development, and it is honest to say what has been tried:

- The steps in this guide work on Windows and on Linux: after every change, GitHub installs EE2Native on a clean computer of each kind, makes a port of the demo program, runs it, looks at its picture, changes it and packs it. macOS has its own code in the tool but has not been tried yet.
- No commercial game has been tested yet. Expect missing library functions, and games that stop before the first picture.
- Games that load more program code from the disc while they run (overlays) do not work yet.
- Some functions do not decompile to clean C. Their assembly and C++ translation are always there.

If something goes wrong, open an [issue](https://github.com/YousefAshraf4/EE2Native/issues) with the last lines the tool printed. Do not attach game files.
