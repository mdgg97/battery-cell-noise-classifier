CC      ?= gcc
CFLAGS  ?= -std=c99 -Wall -Wextra -Werror -pedantic -O2
PYTHON  ?= python3
BUILD   := build

.PHONY: all test sil clean

all: test sil

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/test_cell_noise: tests/test_cell_noise.c src/cell_noise.c src/cell_noise.h | $(BUILD)
	$(CC) $(CFLAGS) -Isrc tests/test_cell_noise.c src/cell_noise.c -o $@

$(BUILD)/sil_runner: sil/sil_runner.c src/cell_noise.c src/cell_noise.h | $(BUILD)
	$(CC) $(CFLAGS) -Isrc sil/sil_runner.c src/cell_noise.c -o $@

test: $(BUILD)/test_cell_noise
	./$(BUILD)/test_cell_noise

sil: $(BUILD)/sil_runner
	$(PYTHON) sil/gen_signals.py > $(BUILD)/windows.txt
	./$(BUILD)/sil_runner < $(BUILD)/windows.txt

clean:
	rm -rf $(BUILD)
