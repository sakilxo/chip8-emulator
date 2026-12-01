#ifndef CHIP8_H
#define CHIP8_H

#include <stdint.h>
#include <stdbool.h>

#define CHIP8_MEM_SIZE 4096
#define CHIP8_WIDTH 64
#define CHIP8_HEIGHT 32
#define CHIP8_START_ADDR 0x200
#define CHIP8_FONT_ADDR 0x050
#define CHIP8_STACK_SIZE 16


typedef struct {
    bool shift_uses_vy;     // 8XY6/8XYE: copy VY into VX before shifting
    bool jump_uses_vx;      // BNNN: jump to XNN + VX instead of NNN + V0
    bool load_store_inc_i;  // FX55/FX65: leave I = I + X + 1 after
} Chip8Quirks;

typedef struct {
    uint8_t memory[CHIP8_MEM_SIZE];
    uint8_t V[16];
    uint16_t I;
    uint16_t pc;
    uint16_t stack[CHIP8_STACK_SIZE];
    uint8_t sp;
    uint8_t delay_timer;
    uint8_t sound_timer;
    bool keys[16];      // true = currently held
    uint8_t display[CHIP8_WIDTH * CHIP8_HEIGHT];    // 0 = off, 1 = on
    bool draw_flag;     // display changed
    Chip8Quirks quirks;
} Chip8;

void chip8_init(Chip8 *c, Chip8Quirks quirks);
bool chip8_load_rom(Chip8 *c, const char *path);
void chip8_cycle(Chip8 *c);     // one fetch -> decode -> execute step
void chip8_tick_timers(Chip8 *c);       // call at 60hz
void chip8_dump(const Chip8 *c);        // print reg for debug


#endif