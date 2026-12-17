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

    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--ips") && i + 1 < argc) cfg -> ips = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--scale") && i + 1 < argc) cfg -> scale = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--shift-vy")) cfg -> quirks.shift_uses_vy = true;
        else if (!strcmp(argv[i], "--jump-vx")) cfg -> quirks.jump_uses_vx = true;
        else if (!strcmp(argv[i], "--inc-i")) cfg -> quirks.load_store_inc_i = true;
        else if (argv[i][0] != '-' && !cfg -> rom) cfg -> rom = argv[i];
        else return false;
    }
    return cfg -> rom && cfg -> ips > 0 && cfg -> scale > 0;
}

// audio: a square wave beep while sound_timer > 0
typedef struct { double phase; }BeepState;

static void audio_callback(void *userdata, Uint8 *stream, int len) {
    BeepState *b = userdata;
    int16_t *out = (uint16_t *)stream;
    int samples = len / (int)sizeof(uint16_t);

    for (int i = 0; i < samples; i++) {
        out[i] = b -> phase < 0.5 ? 3000 : -3000;
        b -> phase += 440.0 / 44100.0;
        if (b -> phase >= 1.0) b -> phase -= 1.0;
    }
}

// main
static void reset(Chip8 *c, const Config *cfg) {
    chip8_init(c, cfg -> quirks);
    srand((unsigned)time(NULL));
    chip8_load_rom(c, cfg -> rom);
}

int main(int argc, char **argv) {
    Config cfg;
    if (!parse_args(argc, argv, &cfg)) {
        usage(argv[0]);
        return 1;
    }

    Chip8 chip8;
    chip8_init(&chip8, cfg.quirks);
    srand((unsigned)time(NULL));
    if (!chip8_load_rom(&chip8, cfg.rom)) return 1;

    if (SDL_Init(SDl_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_EVENTS) != 0) {
        fprintf(stderr, "SDL_Init: %s \n", SDL_GetError());
        return 1;
    }

    SDL_Window *window = SDL_CreateWindow("CHIP-8", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, CHIP8_WIDTH * cfg.scale, CHIP8_HEIGHT * cfg.scale, SDL_WINDOW_RESIZABLE);
    SDL_Renderer *renderer = window ? SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC) : NULL;
    if (!window || !renderer) {
        fprintf(stderr, "SDL window/renderer: %s \n", SDL_GetError());
        return 1;
    }

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");        // crisp pixels 
    SDL_RenderSetLogicalSize(renderer, CHIP8_WIDTH, CHIP8_HEIGHT);
    SDL_Texture *texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, CHIP8_WIDTH, CHIP8_HEIGHT);

    BeepState beep = {0};
    SDL_AudioSpec want = {0}, have;
    want.freq = 44100;
    want.format = AUDIO_S16SYS;
    want.channels = 1;
    want.samples = 512;
    want.callback = audio_callback;
    want.userdata = &beep;
    SDL_AudioDeviceID audio = SDL_OpenAdudioDevice(NULL, 0, &want, &have, 0);

    if (!audio) fprintf(stderr, "audio disabled: %s \n", SDL_GetError());

    const double frame_ms = 1000.0 / 60.0;
    const uint64_t freq = SDL_GetPerformanceFrequency();
    uint64_t last = SDL_GetPerformanceCounter();
    double acc = 0.0;
    double cycle_credit = 0.0;
    bool running = true, paused = false;
    uint32_t pixels[CHIP8_WIDTH * CHIP8_HEIGHT];

    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) {
                running = false;
            } else if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                switch (e.key.keysym.scancode) {
                case SDL_SCANCODE_ESCAPE: running = false; break;
                case SDL_SCANCODE_P: paused = !paused; break;
                case SDL_SCANCODE_SPACE:
                    if (paused) {
                        chip8_dump(&chip8);
                        chip8_cycle(&chip8);
                    }
                    break;
                case SDL_SCANCODE_RETURN:       // R is a chip8 key, enter to reset
                    reset(&chip8, &cfg);
                    break;
                default: break;
                }
            }
        }

        const Uint8 *kb = SDL_GetKeyboardState(NULL);
        for (int k = 0; k < 16; k++) chip8.keys[k] = kb[KEYMAP[k]];

        uint64_t now = SDL_GetPerformanceCounter();
        acc += (double)(now - last) * 1000.0 / (double)freq;
        last = now;
        if (acc > 100.0) acc = 100.0;           // dont spiral after a stall

        while (acc >= frame_ms) {
            acc -= frame_ms;
            if (paused) continue;       // run ips/60 intruc per 60hz frame
            cycle_credit += (double)cfg.ips / 60.0;
            while (cycle_credit >= 1.0) {
                chip8_cycle(&chip8);
                cycle_credit -= 1.0;
            }
            chip8_tick_timers(&chip8);
        }

        if (audio) SDL_PauseAudioDevice(audio, !(chip8.sound_timer > 0 && !paused));

        if (chip8.draw_flag) {
            for (int i = 0; i < CHIP8_WIDTH * CHIP8_HEIGHT; i++)
                pixels[i] = chip8.display[i] ? COLOR_ON : COLOR_OFF;
        
            SDL_UpdateTexture(texture, NULL, pixels, CHIP8_WIDTH * sizeof(uint32_t));
            chip8.draw_flag = false;
        }

        SDL_RenderClear(renderer);
        SDL_RenderCopy(renderer, texture, NULL, NULL);
        SDL_RenderPresent(renderer);
        SDL_Delay(1);
    }

    if (audio) SDL_CloseAudioDevice(audio);
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;

}