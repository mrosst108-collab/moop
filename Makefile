CC      ?= cc
# C23 everywhere: newer compilers accept -std=c23, gcc 13 still calls it c2x.
CSTD    := $(shell $(CC) -std=c23 -E -x c /dev/null >/dev/null 2>&1 && echo c23 || echo c2x)
CFLAGS  ?= -std=$(CSTD) -Wall -Wextra -Wpedantic -g
BUILD   := build
BIN     := $(BUILD)/moop
SRC     := $(wildcard src/*.c)
OBJ     := $(SRC:src/%.c=$(BUILD)/%.o)
TESTBIN := $(BUILD)/test_core $(BUILD)/test_state_model

all: $(BIN)

$(BIN): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $^

HDR     := $(wildcard src/*.h)

$(BUILD)/%.o: src/%.c $(HDR) | $(BUILD)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD):
	mkdir -p $(BUILD)

$(TESTBIN): $(BUILD)/%: tests/%.c tests/body.h $(filter-out $(BUILD)/main.o,$(OBJ)) | $(BUILD)
	$(CC) $(CFLAGS) -Isrc -o $@ $(filter-out %.h,$^)

# Optimized: these run the core over millions of states.
ENUMBIN := $(BUILD)/exhaustive $(BUILD)/epochs $(BUILD)/test_epoch_map
$(ENUMBIN): $(BUILD)/%: tests/%.c tests/body.h tests/epoch_map.h src/tapeloop.c src/gates.c $(HDR) | $(BUILD)
	$(CC) $(CFLAGS) -O2 -Isrc -o $@ $(filter %.c,$^) -lm

test: $(BIN) $(TESTBIN) $(ENUMBIN)
	sh tests/run_tests.sh

clean:
	rm -rf $(BUILD)

.PHONY: all test clean
