# FFract

Fractals for the Atari ST, STE, TT and Falcon: the Mandelbrot set, Julia sets, the burning ship and the tricorn. It works with whole numbers of 16 or 32 bits on every machine, and with a 68881 or 68882 if
there is one. It runs in a GEM window under TOS, MultiTOS and the like, also in ST low, and was made with SpIDE, from the [spasm](https://github.com/FrankBRetro/spasm) project.

![FFract in ST low, and with 256 colours](docs/ffract.png)

## Use

Draw a box with the mouse, and it fills the window. A double click goes closer to that point, with Shift farther away; `+` and `-` do it in the middle, and the arrow keys move. *Back* (^Z) goes
back up to 20 places. *Kind > Julia of a point* waits for a click in the Mandelbrot set, and shows the Julia set that belongs to it.

The picture comes in the background: first every eighth dot, then box by box, and a box whose edge is all the same is filled at once. Other programs, and FFract's own menus, can be used meanwhile.
The title tells how far it is, and in the end how long it took and with which numbers.

In SpriNTtoMac with several processors they share the boxes among them: four are more than four times as fast as one. On an ST it works as before, one dot after another, a little faster than it did.

*Options...* (^E) has the place in numbers, how many steps are tried before a point counts as black (0: more the closer one gets), and which numbers are used:

| | good for a width of about | |
|---|---|---|
| 16 bits | 4 to 0.6 | three multiplications of the 68000 for each step: the fastest |
| 32 bits | down to 0.00001 | put together from ten of them on a 68000; a 68020 and up does it with three of its own |
| 68882 | down to 0.0000000000005 | with 64 bits, starting from numbers with 53 |

*The best* takes the fastest that is exact enough for the place. If the title says *too deep*, neighbouring dots are the same number already.

With 256 colours it has its own 228, and the button with the palette changes them at once. With 16 colours it changes 12 of them while its window is in front, and leaves the greys of the windows alone; if that
disturbs other programs, switch it off in the options. With 2 and 4 colours it makes stripes.

## Files

*Save place...* writes a small text, `.FFR`, that *Open...* takes again. *Picture...* writes an `.IMG` file with 256 colours, whatever the screen has, and *Copy* puts the same into the clipboard, for FPaint, FDraw and others.

## Scripts

With STREX, under MultiTOS, the port is `FFRACT.1`.

| | |
|---|---|
| `VIEW [x y width]` | goes there, or tells where it is |
| `KIND [MANDELBROT\|JULIA\|SHIP\|TRICORN]`, `JULIA x y`, `ZOOM factor`, `HOME`, `BACK` | |
| `STEPS n`, `ENGINE [BEST\|16\|32\|68882]`, `COLOURS RAINBOW\|FIRE\|OCEAN\|FOREST\|GREY` | |
| `WAIT` | answers when the picture is done: how many 200ths of a second it took |
| `STATE`, `STOP` | per cent |
| `PICTURE path`, `OPEN path`, `SAVE path` | |

```rexx
/* 20 pictures, each closer than the one before */
options results
address 'FFRACT.1'
'VIEW -0.743643887 0.131825904 4'
do i = 1 to 20
  'WAIT'
  'PICTURE C:\ZOOM\F' || i || '.IMG'
  'ZOOM 1.5'
end
```

The port also knows what every program made with SpIDE does: `GET`, `SET`, `CLICK`, `MENU`, `KEY`, `TYPE`, `FORMS`, `CONTROLS`, `THEME`, `ERROR`, `VERSION`, `QUIT`.

## Building

`make` in this folder, with the spasm project beside it (or `make SPASM=/where/it/is`). `FFRACT.PRG` is for every Atari, and finds a 68020 and a 68882 by itself; `FFRAC030.PRG` is compiled for a 68030 and up,
which matters little, since the work is done in `ITER.S`. `make test` runs the tests on a simulated Atari. `FFRACT.PRJ` opens in SpIDE on the Atari too.

## Known limits

On screens with more than 256 colours the picture is drawn with short lines, which is slow, and in the 16 colours of the system. A box that is filled can hide something thin that is inside; switch *Fill what is the same all round* off to be sure.
**Tested in the simulator of the spasm project so far, which knows a 68882 but no real speed: how fast it is on an Atari has not been measured yet.**

MIT licence, see LICENSE.
