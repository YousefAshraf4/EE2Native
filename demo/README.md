# Demo

`demo.elf` is a small PlayStation 2 program that draws a turning cube. It is here so that you can try EE2Native without a game, and so that every change to EE2Native can be tested automatically:

```
python ee2native.py new demo/demo.elf --name Demo --make
python ee2native.py run demo
```

`demo.c` is its source. It is built with the [PS2DEV](https://github.com/ps2dev/ps2dev) toolchain and contains library code from [PS2SDK](https://github.com/ps2dev/ps2sdk), which is licensed under the Academic Free License 2.0.
