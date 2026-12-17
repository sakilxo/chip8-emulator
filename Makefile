CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -O2
SDL_CFLAGS = $(shell sdl2-config --cflags)
SDL_LIBS = $(shell sdl2-config --libs)

BUILD := build
SRC := src/chip8.c src/main.c

all: $(BUILD)/chip8

$(BUILD)/chip8: $(SRC) src/chip8.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(SDL_CFLAGS) $(SRC) -o $@ $(SDL_LIBS)

test: $(BUILD)/test_core
	./$(BUILD)/test_core

$(BUILD)/test_core: tests/test_core.c src/chip8.c src/chip8.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -Isrc tests/test_core.c src/chip8.c -o $@

clean:
	rm -rf $(BUILD)

.PHONY: all test clean