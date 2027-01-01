# EE2Native

EE2Native is a reverse engineering and static recompilation toolkit for the PlayStation 2. It translates a game's original Emotion Engine machine code into C++ that can be compiled as a native PC program, rather than emulating the console.

The name says what it does. *EE* is the **Emotion Engine**, the main processor of the PS2: Emotion Engine code goes in, a native program comes out.

It brings the whole porting workflow into one tool: disc import, code browsing, decompilation, recompilation, building, running and crash analysis. Its recompilation engine, in the [engine](engine) folder, is based on the open-source [PS2Recomp](https://github.com/ran-j/PS2Recomp) project and developed further here.

![The window of EE2Native with the demo program running as a PC program](docs/window.png)

EE2Native includes no game files. Users must supply their own legally obtained copies.

## Use it in your browser

**[Open EE2Native](https://yousefashraf4.github.io/EE2Native/)**, choose a disc image or a PS2 program, and read its code as C, assembly and C++. There is nothing to install, and your game never leaves your computer. To build and play the port, download the project from the page and go on with EE2Native on your computer.

## Install it

```
git clone https://github.com/YousefAshraf4/EE2Native.git
cd EE2Native
python ee2native.py
```

The window opens in your browser and shows what to install. On Windows you can double-click `EE2Native.bat` instead. Every step is a command too, for example `python ee2native.py new "My Game.iso" --make`.

**[Read the guide](docs/GUIDE.md)** for the programs to install first, and for how to fix, read, change and pack a port.

> **In active development.** It works on Windows and Linux. 99.4% of what 55 test programs print matches recordings from a real PlayStation 2. It has been tested with homebrew programs, not yet with commercial games.

## Licence

EE2Native is free software under the [GNU General Public License, version 3](LICENSE), the licence of the PS2Recomp code it builds on. See [engine/EE2NATIVE.md](engine/EE2NATIVE.md) for where the engine comes from and what is different.
