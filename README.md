# EE2Native

EE2Native is a reverse engineering and static recompilation toolkit for the PlayStation 2. It translates a game's original Emotion Engine machine code into C++ that can be compiled as a native PC program, rather than emulating the console.

It brings the whole porting workflow into one tool: disc import, code browsing, decompilation, recompilation, building, running and crash analysis. Its recompilation engine, in the [engine](engine) folder, is based on the open-source [PS2Recomp](https://github.com/ran-j/PS2Recomp) project and developed further here.

EE2Native includes no game files. Users must supply their own legally obtained copies.

## Quick start

```
git clone https://github.com/YousefAshraf4/EE2Native.git
cd EE2Native
python ee2native.py setup
python ee2native.py new "My Game.iso" --name "My Game" --make
python ee2native.py autofix my-game
```

**[Read the guide](docs/GUIDE.md)** for the programs to install first, and for how to fix, read, change and pack a port.

> **In active development.** The tool runs from the command line today; a window for it is being made. It works on Windows and Linux, and it has been tested with homebrew programs, not yet with commercial games.

## Licence

EE2Native is free software under the [GNU General Public License, version 3](LICENSE), the licence of the PS2Recomp code it builds on. See [engine/EE2NATIVE.md](engine/EE2NATIVE.md) for where the engine comes from and what is different.
