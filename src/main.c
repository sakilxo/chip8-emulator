#include "chip8.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <SDL.h>


// config

typedef struct {
    const char *rom;
    int ips;        // chip-8 instruc per sec
    int scale;      // window pixel per chip-8 pixel
    Chip8Quirks quirks;
} Config;