CC      ?= cc
# C23 everywhere: newer compilers accept -std=c23, gcc 13 still calls it c2x.
CSTD    := $(shell $(CC) -std=c23 -E -x c /dev/null >/dev/null 2>&1 && echo c23 || echo c2x)
CFLAGS  ?= -std=$(CSTD) -Wall -Wextra -Wpedantic -g
BUILD   := build
BIN     := $(BUILD)/moop
SRC     := $(wildcard src/*.c)
OBJ     := $(SRC:src/%.c=$(BUILD)/%.o)
TESTBIN := $(BUILD)/test_core $(BUILD)/test_tape
CORE    := src/bridge.c src/gates.c src/tapeloop.c

all: $(BIN)

$(BIN): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $^

HDR     := $(wildcard src/*.h)

$(BUILD)/%.o: src/%.c $(HDR) | $(BUILD)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD):
	mkdir -p $(BUILD)

$(TESTBIN): $(BUILD)/%: tests/%.c $(filter-out $(BUILD)/main.o,$(OBJ)) | $(BUILD)
	$(CC) $(CFLAGS) -Isrc -o $@ $^

test: $(BIN) $(TESTBIN)
	sh tests/run_tests.sh

# Every configuration of the 8x13 core: too slow for every `make test`.
exhaustive: | $(BUILD)
	$(CC) $(CFLAGS) -O2 -Isrc -o $(BUILD)/exhaustive tests/test_tape.c $(CORE)
	$(BUILD)/exhaustive --exhaustive

clean:
	rm -rf $(BUILD)

.PHONY: all test exhaustive clean
