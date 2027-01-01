# How to use EE2Native

This guide takes you from a PlayStation 2 disc image to a program that runs on your PC, then shows how to read and change the game's code. The *EE* in EE2Native stands for the Emotion Engine, the PS2's main processor.

EE2Native opens as a page in your browser. The page comes from your own computer and nothing leaves it. Every step also exists as a command, for people who prefer to type or want to write scripts.

- [Without installing anything](#without-installing-anything)
- [1. Install it](#1-install-it)
- [2. Make your first port](#2-make-your-first-port)
- [3. When the port does not work yet](#3-when-the-port-does-not-work-yet)
- [4. Read the game's code](#4-read-the-games-code)
- [5. Change the game](#5-change-the-game)
- [6. Pack the port](#6-pack-the-port)
- [Controls](#controls)
- [All commands](#all-commands)
- [What to expect](#what-to-expect)

## Without installing anything

EE2Native also runs as a website. It is not online yet; [site/README.md](../site/README.md) says how to start it on your own computer. Open it in a current version of Chrome, Edge, Firefox or Safari and choose a disc image, a folder or a program, as in section 2. Without a disc at hand, press **Try it with the demo program**. The first visit downloads about 10 MB.

Your game stays on your computer. The page reads the file where it is and does all the work in your browser; there is no server that could receive it. Projects are kept in the browser, so they are there again on your next visit, but not in another browser. Clearing the browser's data removes them: download a project that you want to keep.

| On the website | Needs EE2Native on a computer |
| --- | --- |
| Open a disc image, a folder or a program | Build the PC program |
| Find the functions and the text of the game | Play it |
| Read the code as C, assembly and C++ ([section 4](#4-read-the-games-code)) | Test and fix it, see its problems |
| Give functions names and notes | Pack it for other computers |
| Write patches, fixes and your own C++ ([section 5](#5-change-the-game)) | |
| Translate the game to C++ | |

A browser has no C++ compiler, which is why the last steps need a computer. To go on there, press **Download the project** on the website and install EE2Native as below. Choose the downloaded `.zip` under **New port**, and then your disc when the **Port** page asks for it. Names, notes, fixes, patches and your own C++ come along. With commands:

```
python ee2native.py new my-game-ee2native.zip
python ee2native.py disc my-game "C:\Games\My Game.iso"
python ee2native.py make my-game
```

The file also has the translated and the decompiled code in its `code` folder, if you only want to read it. Open project files only from people you trust: the C++ in them becomes part of the program that you build.

To put the website on a server of your own, see [site/README.md](../site/README.md).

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
python ee2native.py
```

On Windows you can double-click `EE2Native.bat` instead of typing the last line. Your browser opens with a list of what your computer has. If something is missing, the list shows the command that installs it. Then press **Set up EE2Native**. It builds the recompiler and installs the decompiler, which takes several minutes, and you do it once.

Keep the black window open while you work: it is the program behind the page.

> On Linux and macOS, type `python3` where this guide says `python`.

Without Git you can also press **Code**, then **Download ZIP** on the GitHub page and unpack it. The setup itself still needs Git.

As commands, these two steps are `python ee2native.py doctor` and `python ee2native.py setup`.

## 2. Make your first port

You need an image of a disc you own, as an `.iso` file. The `.bin` file of a CD game works too. Unpack `.chd`, `.cso`, `.zip` and `.7z` files first.

On the first page, press **Choose file** and pick the image. Give the port a name and press **Make the port**.

EE2Native copies the files from the disc, finds the game's main program and its functions, translates them to C++ and compiles the result. The log at the bottom shows what it is doing. The first build also compiles the PS2 runtime, so it takes longer than later ones. A large game can take a long time. You can also choose a folder with the disc's files, or a single PS2 program (`.elf`).

![The page of a port, with its four steps and the picture of the last run](window.png)

When it is built:

- **Play** starts the port in its own window.
- **Test and fix** runs the port for 20 seconds at a time, reads what went wrong, applies a fix that is safe to try and starts again, up to 12 times. It stops when the port shows a picture or when it has no more fixes to try. It takes a fix back if it did not help.

The same with commands:

```
python ee2native.py new "C:\Games\My Game.iso" --name "My Game" --make
python ee2native.py run my-game
python ee2native.py autofix my-game
```

The last line that `new` prints shows the project's short name, here `my-game`. Every other command uses that name, and `python ee2native.py list` shows it again.

This is what the cube example of the free PS2 development kit looks like as a PC program:

![A blue cube face on a black background](cube.png)

## 3. When the port does not work yet

Most games need work before they play. After each run, the **Problems** page lists what went wrong, with a button for each fix that is worth a try. The commands `run` and `autofix` print the same list.

| The tool says | What it means | What to do |
| --- | --- | --- |
| Code at 0x… runs slowly | The recompiler missed a place where the game jumps to. The port interprets that code, which works but is slow. | **Add this entry point**, then **Build again** |
| The port waits in *function* | The game waits for something that does not answer. | **Skip** that function |
| *Name* is not supported yet | The game calls a PS2 library function that the engine does not have. | Skip it with the answer 0, or 1 |
| The game loads more code while it runs | Part of the game's program comes from another file on the disc. The port interpreted it, which works but is slow, and EE2Native kept a copy of it. | **Build again**: the code is translated too |
| The game starts *program* | The disc has more than one program, and the game went on with the next one. | **Build again**, as above |
| Jump out of the program | An earlier problem probably left a bad pointer. | Look at the other problems first |
| No answer from sound/input processor service | The game talks to the PS2's second processor and gets no reply. | Skip the function that asks, if the port waits there |
| The game reads the disc directly | It needs the whole disc image. | Create the project from the `.iso`, not from a folder |

There are five kinds of fix. The **Changes** page lists the ones you use, and takes them back. As commands:

| Fix | Effect |
| --- | --- |
| `ret0` | The function does nothing and answers 0. |
| `ret1` | The function does nothing and answers 1. |
| `reta0` | The function does nothing and answers its first argument. |
| `bind` | The engine's own version of a PS2 library function runs instead. Give its name: `python ee2native.py fix my-game bind 0x0010D700 sceCdRead` |
| `entry` | The recompiler treats the address as a place where code starts. Run `make` afterwards. |

All except `entry` work the next time the port starts, without a new build.

If the game has no names for its functions, import them from [Ghidra](https://ghidra-sre.org/). Run the script `ExportPS2Functions.java` from the `engine` folder there, then press **Import list** on the **Changes** page and build again, or type:

```
python ee2native.py map my-game functions.csv
python ee2native.py make my-game
```

## 4. Read the game's code

The **Code** page lists every function. Choose one to read it as C, as assembly, or as the C++ that the port runs. The names in the code are links. Next to it are the functions that call it, the ones it calls and the text it uses.

![A function as C, with the list of functions and its callers](code.png)

The **Text** page lists the text in the program. It is a good place to start: search for a word you see in the game, open the function that uses it, and follow its callers from there.

When you know what a function does, click its name and type a new one. The new name shows everywhere, and after the next build in the C++ code too. There is also a place for a note.

As commands:

```
python ee2native.py functions my-game              # every function: address, size, name
python ee2native.py functions my-game draw         # only names with "draw"
python ee2native.py strings my-game "game over"    # text, and the functions that use it
python ee2native.py callers my-game draw_cube      # what calls this function
python ee2native.py c my-game draw_cube            # the function as C
python ee2native.py asm my-game 0x00100310         # the function as assembly
python ee2native.py rename my-game 0x00100310 drawCube
```

A function can be given by its name or by its address.

To get C and assembly files of every function at once, press **Write all code to files** on the **Port** page, or type `python ee2native.py decompile my-game`.

The files are in `workspace/projects/my-game/decompiled`. The C code is there to read and to learn from. The port itself is built from the C++ files in `port/generated`, which follow the original instruction by instruction.

## 5. Change the game

**PCSX2 patches.** A `.pnach` file, for example for widescreen, can be used as it is: press **Import .pnach** on the **Changes** page, or type `python ee2native.py pnach my-game widescreen.pnach`. Patches that change code need a new build. You can also add single patches on that page.

**Your own C++ instead of a game function.** Press **Rewrite in C++** on the function's page, or type `python ee2native.py replace my-game draw_cube` to get a file for your own editor. The file starts with code that runs the original, followed by the decompiled function as a comment. Change it to what you want:

```cpp
#include "ee2n.h"

EE2N_REPLACE(0x00100310, givePlayerHealth)
{
    uint32_t player = ee2n::arg(ctx, 0);                 // first argument
    ee2n::at<float>(rdram, player + 0x20) = 100.0f;      // write to the game's memory
    ee2n::giveBack(ctx, 1);                              // answer
}
```

**Your own C++ at one instruction.** Type `python ee2native.py hook my-game 0x00100324`:

```cpp
#include "ee2n.h"

EE2N_HOOK(0x00100324, jumpHigher)
{
    ctx->f[12] *= 2.0f;                                  // register $f12
}
```

Press **Build again**, or type `python ee2native.py make my-game`, after you change your files. Only what changed is compiled again.

**Where things are,** in `workspace/projects/my-game`:

| Folder | What is in it |
| --- | --- |
| `disc` | The files from your disc. |
| `port/src` | Your code: `main.cpp`, replacements and hooks. The tool never overwrites files here. |
| `port/generated` | The translated game. It is written again by every `make`, so do not edit it. |
| `port/bin` | The finished program. |
| `cache/screen.png` | A picture of the last run. |

## 6. Pack the port

Press **Pack for another computer** on the **Port** page, or type `python ee2native.py export my-game`.

This makes a `.zip` in `workspace/projects/my-game/export` with the program and a start file (`Play.bat` on Windows, `play.sh` elsewhere). It has no files from the disc: whoever uses it copies the files of their own disc into its `disc` folder. For a copy for yourself, choose **Include the disc files**, or add `--with-disc`.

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

The picture keeps the 4:3 shape of a television. F11 switches to full screen. F1 opens the engine's debugger. Close the window to quit.

## All commands

`python ee2native.py <command> --help` explains each one.

| Command | What it does |
| --- | --- |
| `app`, or no command | Opens the page in your browser. `--port 8000` sets its address, `--no-browser` only prints it. |
| `doctor` | Shows what this computer has and what is missing. |
| `setup` | Builds the engine and installs the decompiler. |
| `list` | Lists your projects. |
| `new <source>` | Creates a project from a disc image, a folder, a program, or a project file from the website. `--name` names it, `--make` also builds it. |
| `disc <project> <source>` | Adds the disc to a project that came from the website. |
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
- The engine was compared with a real PlayStation 2. 55 test programs, whose output was recorded on a console, run as ports and print 7,902 of 7,947 lines exactly as the console did. The rest are rounding in the last digit, two flags of the floating point unit and one way of chaining branches that no compiler produces. `tests/hardware.py` repeats the comparison.
- Most commercial games have no list of their functions. In programs where the right answer is known, EE2Native finds 99% of them without the list. `tests/functions.py` repeats the measurement.
- No commercial game has been tested yet. Expect missing library functions, and games that stop before the first picture.
- Code that a game loads from the disc while it runs (overlays), and other programs that it starts, are interpreted the first time and translated in the next build. That works for the parts of the game that you have played so far, so build again after you have come further.
- The website is tested in Chrome after every change, by opening the demo, reading and changing its code and downloading the project. It makes the same C++ files as a computer does. Firefox and Safari have what it needs, but it has not been tried in them.
- Some functions do not decompile to clean C. Their assembly and C++ translation are always there.

If something goes wrong, open an [issue](https://github.com/YousefAshraf4/EE2Native/issues) with the last lines the tool printed. Do not attach game files.
