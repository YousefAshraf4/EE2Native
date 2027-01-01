# EE2Native's engine

This folder started as a copy of [PS2Recomp](https://github.com/ran-j/PS2Recomp) by ran-j and its
contributors, commit `d21b8ac6cdb50e76e9f5417619cc07d5b4b4dac9`, licensed under the GNU General Public
License version 3 (see `LICENSE`). EE2Native develops its copy independently, so problems you find here
belong in the EE2Native repository, not in PS2Recomp's.

Left out of the copy: `ps2xStudio`, `android`, `vita` and `ps2xRuntime/vita`.

## What is different

- **Checked against a real console.** `tests/hardware.py` in the main folder translates the test programs of
  [ps2autotests](https://github.com/unknownbrackets/ps2autotests), runs them and compares what they print with
  recordings from a real PlayStation 2. Much of the list below comes from the differences it found.
- **Floating point like the console.** The processor and both vector units round toward zero, have no infinities
  and no NaN, and treat very small numbers as zero, as the original chips do. The console's multiplier is one unit
  low for some inputs. That is left out on purpose, because it would cost speed everywhere.
- **New vector unit interpreter.** Every instruction pair is decoded once. Stalls, the delays of Q, P and the flags,
  branches in delay slots and the timing of XGKICK follow the hardware. It is about 17 times as fast as before.
- **Code that was not translated still runs.** An interpreter, made from the same rules as the recompiler, takes over
  for functions that the recompiler missed and for code that the game loads while it runs.
- **Code that the game loads is translated too.** The runtime saves what it had to interpret, and the next build has it
  as a module of its own. Several pieces of code for the same address are told apart by their content.
- **Games with more than one program.** `LoadExecPS2` and `ExecPS2` end the running program and go on with the next one,
  with its arguments, in the same window.
- **One scheduler for threads, interrupts and alarms.** The game's threads run on one thread of the computer, with the
  priorities and the order of the console's kernel.
- **The status register of the graphics chip.** It reports the vertical sync and the end of a drawing like the console,
  at the right time, and interrupts when the program asks for it. Programs that wait for it no longer hang.
- **The picture has the shape of a television, 4:3,** whatever its number of pixels.
- **Sound and input processor messages on the wire level.** Programs that bring their own version of the SIF library
  work, because the engine answers the messages instead of replacing the functions.
- **Functions in programs without names.** The analyzer can take its list of functions from outside. EE2Native's own
  search (`ee2native/detect.py`) finds 99% of them in the programs it was measured with, `tests/functions.py` repeats
  the measurement.
- **Windows and Linux are built and run after every change**, including a port of the demo program.
