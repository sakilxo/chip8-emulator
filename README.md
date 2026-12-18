# chip8-interpreter

a CHIP-8 interpreter written in C11 with SDL2. The CPU core is completely separate from the display/input layer, so it is easy to read, test, and
reuse.

![octojam1-title](docs/octojam1title.png)

---

## Overview


CHIP-8 is a tiny virtual machine designed in the 1970s to make writing games for early microcomputers easier. This project implements it from
scratch: it loads a .ch8 ROM, executes its instructions, draws to a 64x32 monochrome display, reads a 16-key hex keypad, and plays a beep.

CHIP-8 was never real hardware, so this is an interpreter rather than an emulator. It was built as a learning project to practice low-level C, bit
manipulation, and the fetch-decode-execute cycle that every CPU emulator is built on.

| Parameter | Value |
|-----------|-------|
| Language	| C11 |
| Graphics / input / audio	| SDL2 |
| Display	| 64x32 monochrome, scaled to any window size |
| Memory	| 4 KB, programs load at ```0x200``` |
| Default speed |	700 instructions per second |
| Timers	| Delay and sound timers at 60 Hz |

---

## Features

* All standard CHIP-8 opcodes implemented
* Built-in hex font (sprites for 0-F)
* Accurate sprite drawing with XOR, collision flag, and edge clipping
* 60 Hz delay and sound timers, independent of CPU speed
* Square-wave beep while the sound timer is active
* Adjustable CPU speed and window scale from the command line
* Runtime quirk flags for behaviors that differ between interpreters (COSMAC VIP vs. SUPER-CHIP)
* Pause, single-step with register dump, and reset for debugging
* Headless unit tests for the core (no SDL needed)
* Resizable window with crisp, nearest neighbor scaling

---

## Project Structure

```
chip8-interpreter/
├── Makefile
├── README.md
├── docs/
│   └── screenshots     // screenshots used in this README
├── roms/               // .ch8 ROM files
└── src/
    ├── chip8.h         // core state and public API (no SDL)
    ├── chip8.c         // fetch / decode / execute, all opcodes
    └── main.c          // SDL2 front end: window, input, timing, audio, CLI
```

---

## What Each File Does

```src/chip8.h```
Defines the Chip8 struct (memory, registers, stack, timers, keypad state, display buffer), the Chip8Quirks options, the machine constants, and the
functions the front end can call.

```src/chip8.c```
The interpreter itself. It contains the font data, ROM loading, the chip8_cycle() function that runs one instruction, the sprite-drawing routine,
and the 60 Hz timer tick. It has no dependency on SDL.

```src/main.c```
The SDL2 front end. It parses command-line options, creates the window and renderer, maps the keyboard to the hex keypad, runs the 60 Hz main
loop, converts the display buffer to a texture, and generates the beep.

---

## Controls

The CHIP-8 hex keypad is mapped to the left side of a QWERTY keyboard:

```
CHIP-8 keypad      Keyboard
 1 2 3 C            1 2 3 4
 4 5 6 D            Q W E R
 7 8 9 E            A S D F
 A 0 B F            Z X C V
```

| Key	|Action|
|----|---|
|```Esc```|	Quit|
|```P```|Pause / resume|
|```Space```	|Execute one instruction while paused (prints registers)|
|```Return```|	Reset the ROM|

---

## How It Works

The machine

|Component |	Details |
|------|--------|
|Memory	|4096 bytes. Font stored at ```0x050```, programs start at ```0x200```|
|Registers	|16 8-bit registers ```V0-VF``` (```VF``` is also the flag register)|
|Index register ```I```	|16-bit, used for memory addresses|
|Program counter	|Points at the next instruction|
|Stack|	16 entries, holds return addresses for subroutines|
|Timers|	Delay and sound, both count down at 60 Hz|
|Display	|64x32 pixels, each on or off|
|Keypad	|16 keys, ```0```-```F``|

### The cycle

Every instruction goes through the same three steps in chip8_cycle():

1. Fetch: read two bytes at the program counter and combine them into one 16-bit opcode, then advance the program counter by 2.
2. Decode: split the opcode into its parts: the first nibble picks the instruction family, and X, Y, N, NN, NNN are extracted as operands.
3. Execute: a switch on the first nibble runs the matching instruction.

### Timing

The main loop in main.c runs at 60 Hz. Each frame it executes ips / 60 instructions, ticks the delay and sound timers once, and redraws the
screen if anything changed. This keeps timers at the correct rate no matter how fast the CPU is set.

### Drawing

DXYN draws an 8-pixel-wide, N-row-tall sprite from memory at I. Pixels are XORed onto the screen, and VF is set to 1 if any pixel was turned off
(collision). The starting position wraps around the screen, but the sprite itself is clipped at the edges.

### Quirks

Different CHIP-8 interpreters over the years behave differently in a few places. These are controlled by flags:

| Flag	| Instructions affected	| Behavior when set| 
|------| -----| -----| 
| ```--shift-vy```| 	```8XY6```, ```8XYE```| 	Copy ```VY``` into ```VX``` before shifting (COSMAC VIP)| 
| ```--jump-vx```| 	```BNNN```	| Jump to ```XNN + VX``` instead of ```NNN + V0``` (SUPER-CHIP)| 
| ```--inc-i```| 	```FX55```, ```FX65```| 	Leave ```I``` incremented after load/store (COSMAC VIP)| 

*With no flags, the defaults match what most modern ROMs and test suites expect.*

## Screenshots

![dino-run](docs/dinorun.png)

![flight-runner](docs/flightrunner.png)
