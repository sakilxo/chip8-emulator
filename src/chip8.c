#include "chip8.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const uint8_t FONT[80] = {
    0xF0, 0x90, 0x90, 0x90, 0xF0,   // 0
    0x20, 0x60, 0x20, 0x20, 0x70,   // 1
    0xF0, 0x10, 0xF0, 0x80, 0xF0,   // 2
    0xF0, 0x10, 0xF0, 0x10, 0xF0,   // 3
    0x90, 0x90, 0xF0, 0x10, 0x10,   // 4
    0xF0, 0x80, 0xF0, 0x10, 0xF0,   // 5
    0xF0, 0x80, 0xF0, 0x90, 0xF0,   // 6
    0xF0, 0x10, 0x20, 0x40, 0x40,   // 7
    0xF0, 0x90, 0xF0, 0x90, 0xF0,   // 8
    0xF0, 0x90, 0xF0, 0x10, 0xF0,   // 9
    0xF0, 0x90, 0xF0, 0x90, 0x90,   // A
    0xE0, 0x90, 0xE0, 0x90, 0xE0,   // B
    0xF0, 0x80, 0x80, 0x80, 0xF0,   // C
    0xE0, 0x90, 0x90, 0x90, 0xE0,   // D
    0xF0, 0x80, 0xF0, 0x80, 0xF0,   // E
    0xF0, 0x80, 0xF0, 0x80, 0x80    // F
};

#define MEM(a) c -> memory[(a) & 0x0FFF]

void chip8_init(Chip8 *c, Chip8Quirks quirks) {
    memset(c, 0, sizeof *c);
    c -> pc = CHIP8_START_ADDR;
    c -> quirks = quirks;
    memcpy(&c -> memory[CHIP8_FONT_ADDR], FONT, sizeof FONT);
    c -> draw_flag = true;
    srand(1);   // main.c reseeds with time
}

bool chip8_load_rom(Chip8 *c, const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        perror(path);
        return false;
    }
    size_t max = CHIP8_MEM_SIZE - CHIP8_START_ADDR;
    size_t n = fread(&c -> memory[CHIP8_START_ADDR], 1, max + 1, f);
    fclose(f);
    if (n == 0 || n > max) {
        fprintf(stderr, "%s: bad ROM size (%zu bytes, max %zu) \n", path, n, max);
        return false;
    }
    return true;
}

void chip8_tick_timers(Chip8 *c) {
    if (c -> delay_timer > 0)
        c -> delay_timer--;
    if (c -> sound_timer > 0)
        c -> sound_timer--;
}

static void op_draw(Chip8 *c, uint8_t x, uint8_t y, uint8_t n) {
    // read co ordinates first: x or y maybe 0xF so we overwrite VF 
    uint8_t px = c -> V[x] % CHIP8_WIDTH;
    uint8_t py = c -> V[y] % CHIP8_HEIGHT;
    c -> V[0xF] = 0;

    for (uint8_t row = 0; row < n; row++) {
        if (py + row >= CHIP8_HEIGHT)
            break;      // chip at bottom
        uint8_t sprite = MEM(c -> I + row);
        for (uint8_t col = 0; col < 8; col++) {
            if (px + col >= CHIP8_WIDTH)
                break;      // clip at right side
            if (sprite & (0x80 >> col)) {
                uint8_t *pixel = &c -> display[(py + row) * CHIP8_WIDTH + (px + col)];
                if (*pixel) c -> V[0xF] = 1;
                *pixel ^= 1;
            }
        }
    }
    c -> draw_flag = true;

}

void chip8_cycle(Chip8 *c) {        // fetch
    uint16_t op = (uint16_t)(MEM(c -> pc) << 8 | MEM(c -> pc +1));
    c -> pc = (c -> pc + 2) & 0x0FFF;

    // decode helper
    uint8_t x = (op >> 8) & 0xF;
    uint8_t y = (op >> 4) & 0xF;
    uint8_t n = op & 0xF;
    uint8_t nn = op & 0xFF;
    uint16_t nnn = op & 0xFFF;

    // execute
    switch (op >> 12) {
    case 0x0:
        if (op == 0x00E0) {
            memset(c -> display, 0, sizeof c -> display);
            c -> draw_flag = true;
        } else if (op == 0x00EE) {
            if (c -> sp == 0) {
                fprintf(stderr, "stack underflow at %03X\n", c -> pc -2);
            } else {
                c -> pc = c -> stack[--c -> sp];
            }
        }       // 0NNN is ignored [machine code routine]
        break;

    case 0x1: c -> pc = nnn; break;

    case 0x2:
        if (c -> sp >= CHIP8_STACK_SIZE) {
            fprintf(stderr, "stack overflow at %03X \n", c -> pc - 2);
        } else {
            c -> stack[c -> sp++] = c -> pc;
            c -> pc = nnn;
        }
        break;

    case 0x3: if (c -> V[x] == nn) c -> pc = (c -> pc + 2) & 0xFFF; break;
    
    case 0x4: if (c -> V[x] != nn) c -> pc = (c -> pc + 2) & 0xFFF; break;

    case 0x5: if (n == 0 && c -> V[x] == c -> V[y]) c -> pc = (c -> pc + 2) & 0xFFF; break;

    case 0x6: c -> V[x] = nn; break;

    case 0x7: c -> V[x] += nn; break;       // no carry flag

    case 0x8: {
        uint8_t flag;
        switch (n) {
            case 0x0: c -> V[x] = c -> V[y]; break;
            case 0x1: c -> V[x] |= c -> V[y]; break;
            case 0x2: c -> V[x] &= c -> V[y]; break;
            case 0x3: c -> V[x] ^= c -> V[y]; break;
            case 0x4: {
                uint16_t sum = c -> V[x] + c -> V[y];
                c -> V[x] = sum & 0xFF;
                c -> V[0xF] = sum > 0xFF;   // set vf last so it gets if x == F
                break;
            }
            case 0x5: 
                flag = c -> V[x] >= c -> V[y];
                c -> V[x] -= c -> V[y];
                c -> V[0xF] = flag;
                break;
            case 0x6:
                if (c -> quirks.shift_uses_vy) c -> V[x] = c -> V[y];
                flag = c -> V[x] & 1;
                c -> V[x] >>= 1;
                c -> V[0xF] = flag;
                break;
            case 0x7: 
                flag = c -> V[y] >= c -> V[x];
                c -> V[x] = c -> V [y] - c -> V[x];
                c -> V[0xF] = flag;
                break;
            case 0xE:
                if (c -> quirks.shift_uses_vy) c -> V[x] = c -> V[y];
                flag = (c -> V[x] >> 7) & 1;
                c -> V[x] <<= 1;
                c -> V[0xF] = flag;
                break;
            default:
                fprintf(stderr, "unknown opcode %04X \n", op);
        }
        break;
    }

    case 0x9: if (n == 0 && c -> V[x] != c -> V[y]) c -> pc = (c -> pc + 2) & 0xFFF; break;

    case 0xA: c -> I = nnn; break;

    case 0xB: 
        c -> pc = (nnn + (c -> quirks.jump_uses_vx ? c -> V[x] : c -> V[0])) & 0xFFF; 
    break;

    case 0xC: c -> V[x] = (uint8_t)(rand() & nn); break;

    case 0xD: op_draw(c, x , y, n); break;

    case 0xE:
        if (nn == 0x9E) {
            if (c -> keys[c -> V[x] & 0xF]) c -> pc = (c -> pc + 2) & 0xFFF;
        } else if (nn == 0xA1) {
            if (!c -> keys[c ->V[x] & 0xF]) c -> pc = (c -> pc + 2) & 0xFFF;
        } else {
            fprintf(stderr, "unknown opcode %04X \n", op);
        }
        break;

    case 0xF: 
        switch (nn) {
            case 0x07: c -> V[x] = c -> delay_timer; break;
            case 0x15: c -> delay_timer = c -> V[x]; break;
            case 0x18: c -> sound_timer = c -> V[x]; break;
            case 0x1E:
                c -> I += c -> V[x];
                if (c -> I > 0x0FFF) {
                    c -> V[0xF] = 1;
                    c -> I &= 0x0FFF;
                }
                break;
            case 0x0A: {        // wait for a key, rerun this intruc until one is held
                bool pressed = false;
                for (uint8_t k = 0; k < 16; k++) {
                    if (c -> keys[k]) {
                        c -> V[x] = k;
                        pressed = true;
                        break;
                    }
                }
                if (!pressed) c -> pc = (c -> pc - 2) & 0xFFF;
                break;
            }
            case 0x29: c -> I = CHIP8_FONT_ADDR * (c -> V[x] & 0xF) * 5; break;
            case 0x33: {
                uint8_t v = c -> V[x];
                MEM(c -> I) = v / 100;
                MEM(c -> I + 1) = (v / 10) % 10;
                MEM(c -> I + 2) = v % 10;
                break;
            }
            case 0x55: 
                for (uint8_t i = 0; i <= x; i++) MEM(c -> I + i) = c -> V[i];
                if (c -> quirks.load_store_inc_i) c -> I += x + 1;
                break;
            case 0x65:
                for (uint8_t i = 0; i <= x; i++) c -> V[i] = MEM(c -> I + i);
                if (c -> quirks.load_store_inc_i) c -> I += x + 1;
                break;
            default:
                fprintf(stderr, "unknown opcode %04X \n", op);
        }
        break;
    }
}

void chip8_dump(const Chip8 *c) {
    uint16_t pc = c -> pc;
    uint16_t op = (uint16_t)(c -> memory[pc & 0xFFF] << 8 | c -> memory[(pc + 1) & 0xFFF]);
    printf("PC = %03X OP = %04X I = %03X SP = %u DT = %02X ST = %02X \n", pc, op, c -> I, c -> sp, c -> delay_timer, c -> sound_timer);
    for (int i = 0; i < 16; i++) printf("V%X = %02X %s", i, c -> V[i], i == 7 ? "\n" : " ");
    printf("\n");
}