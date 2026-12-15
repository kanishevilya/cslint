# cslint — static analyzer for a subset of C.
#
# Usage:
#   make            release build      -> build/cslint
#   make debug      debug build        -> build/debug/cslint
#   make asan       sanitizers build   -> build/asan/cslint
#   make clean      remove build output

CC    ?= cc
MODE  ?= release

CSTD  := -std=c11
WARN  := -Wall -Wextra -Wpedantic -Wshadow -Wstrict-prototypes \
         -Wmissing-prototypes -Wpointer-arith -Wcast-qual
CPPFLAGS := -Isrc -MMD -MP

ifeq ($(MODE),release)
  BUILD := build
  OPT   := -O2
else ifeq ($(MODE),debug)
  BUILD := build/debug
  OPT   := -O0 -g3
else ifeq ($(MODE),asan)
  BUILD := build/asan
  OPT   := -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer
  LDFLAGS += -fsanitize=address,undefined
else
  $(error Unknown MODE '$(MODE)': use release, debug or asan)
endif

CFLAGS := $(CSTD) $(WARN) $(OPT) $(EXTRA_CFLAGS)

SRC := $(shell find src -name '*.c' | sort)
OBJ := $(SRC:src/%.c=$(BUILD)/obj/%.o)
BIN := $(BUILD)/cslint

.PHONY: all debug asan clean help

all: $(BIN)

$(BIN): $(OBJ)
	$(CC) $(OBJ) $(LDFLAGS) -o $@

$(BUILD)/obj/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

debug:
	@$(MAKE) --no-print-directory MODE=debug

asan:
	@$(MAKE) --no-print-directory MODE=asan

clean:
	rm -rf build

help:
	@echo "Targets: all (default), debug, asan, clean"

-include $(OBJ:.o=.d)
