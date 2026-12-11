#include "chip8.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <SDL.h>

#define COLOR_ON 0xFFFFFFFFu
#define COLOR_OFF 0xFF000000u

// config

typedef struct {
    const char *rom;
    int ips;        // chip-8 instruc per sec
    int scale;      // window pixel per chip-8 pixel
    Chip8Quirks quirks;
} Config;

static const SDL_Scancode KEYMAP[16] = {
    SDL_SCANCODE_X, SDL_SCANCODE_1, SDL_SCANCODE_2, SDL_SCANCODE_3,     // 0 1 2 3
    SDL_SCANCODE_Q, SDL_SCANCODE_W, SDL_SCANCODE_E, SDL_SCANCODE_A,     // 4 5 6 7
    SDL_SCANCODE_S, SDL_SCANCODE_D, SDL_SCANCODE_Z, SDL_SCANCODE_C,     // 8 9 A B 
    SDL_SCANCODE_4, SDL_SCANCODE_R, SDL_SCANCODE_F, SDL_SCANCODE_V      // C D E F
};

static void usage(const char *prog) {
    fprintf(stderr,
        "usage: %s <rom> [options] \n"
        "  --ips N       instructions per second (default 700) \n"
        "  --scale N     window scale factor (default 12) \n"
        "  --shift-vy    8XY6/8XYE copy VY into VX first (COSMAC VIP) \n"
        "  --jump-vx     BNNN uses VX instead of V0 (SUPER-CHIP) \n"
        "  --inc-i       FX55/FX65 increment I (COSMAC VIP) \n"
        "keys: ESC quit | P pause | SPACE step (while paused) | R reset \n",
        prog);
}

static bool parse_args(int argc, char **argv, Config *cfg) {
    cfg -> rom = NULL;
    cfg -> ips = 700;
    cfg -> scale = 12;
    memset(&cfg -> quirks, 0, sizeof cfg -> quirks);
}