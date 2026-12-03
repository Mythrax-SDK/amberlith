# SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The PS1's frontend (docs/Frontends.md, docs/PS1.md): the report alone, with the judge's selfcheck, the
# libc family's references and the libc suite, as every frontend compiles them (source/portable.txt),
# with ps1/'s own, into amberlith.exe, a PS-X EXE, in C23 with newlib.
#   make -f ps1.mk             with PS1_TOOLCHAIN set to what tools/ps1-toolchain.sh built

ifeq ($(strip $(PS1_TOOLCHAIN)),)
$(error Set PS1_TOOLCHAIN first, to the folder tools/ps1-toolchain.sh built, e.g. export PS1_TOOLCHAIN=/opt/ps1-toolchain)
endif

BUILD   := build-ps1
TARGET  := $(BUILD)/amberlith.exe
CC      := $(PS1_TOOLCHAIN)/bin/mipsel-none-elf-gcc
NM      := $(PS1_TOOLCHAIN)/bin/mipsel-none-elf-nm
SIZE    := $(PS1_TOOLCHAIN)/bin/mipsel-none-elf-size

# The version and the build as the console's Makefile names them (docs/Versions.md)
APP_VERSION := $(strip $(shell cat VERSION))
APP_BUILD   := $(strip $(shell git describe --tags --match 'v[0-9]*' --always --dirty 2>/dev/null || echo unknown))
APP_HASH    := $(strip $(shell git describe --always --dirty --abbrev=7 --exclude='*' 2>/dev/null || echo unknown))

# The R3000A: MIPS I with no floating-point unit, so float and double are GCC's software; no small-data
# block (ps1/exe.ld), each function and object in a section of its own, so the link keeps only what
# the PS1's steps reach
ARCH    := -march=r3000 -mtune=r3000 -msoft-float -mno-abicalls -fno-pic -G0 \
           -ffunction-sections -fdata-sections
SOURCES := $(shell grep -v '^\#' source/portable.txt) ps1/platform_ps1.c ps1/frontend.c ps1/posix.c
OBJECTS := $(patsubst %.c,$(BUILD)/%.o,$(SOURCES)) $(BUILD)/ps1/start.o
# ps1/include gives what newlib leaves to a system and the engine includes (folders, sockets); the
# POSIX feature words open the declarations newlib keeps behind them, the clock and the threads the
# libc suite's system half names, whose calls fail on the PS1 with ENOSYS (ps1/posix.c). The baseline
# keeps 16 timed cases, as the GBA's: the PS1 writes no baseline file, and its steps time nothing.
CFLAGS  := -std=gnu23 -O2 -g -Wall -Wextra -Werror -Wno-unused-parameter -MMD -MP $(ARCH) \
           -DBASELINE_CASES_MAX=16u -D_POSIX_TIMERS -D_POSIX_MONOTONIC_CLOCK -D_POSIX_THREADS \
           -Isource -Ips1 -Ips1/include \
           -DAMBERLITH_VERSION='"$(APP_VERSION)"' -DAMBERLITH_BUILD='"$(APP_BUILD)"' \
           -DAMBERLITH_HASH='"$(APP_HASH)"'
LDFLAGS := $(ARCH) -nostartfiles -T ps1/exe.ld -Wl,--gc-sections -Wl,-Map,$(BUILD)/amberlith.map
LIBS    := -Wl,--start-group -lc -lm -lgcc -Wl,--end-group

.PHONY: all clean
all: $(TARGET)
# A recipe that fails leaves no target behind: an ELF past the PS1's memory is not kept
.DELETE_ON_ERROR:

# An object again when this file changes its flags
$(BUILD)/%.o: %.c ps1.mk
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: %.S ps1.mk
	@mkdir -p $(dir $@)
	$(CC) $(ARCH) -c $< -o $@

# ps1/exe.ld holds the program below the stack's 64 KiB; the link is held to leave the heap at least
# FITS bytes between the program's end and the stack, and says what each part takes of the 2 MiB
FITS := 65536
$(BUILD)/amberlith.elf: $(OBJECTS) ps1/exe.ld
	$(CC) $(LDFLAGS) $(OBJECTS) $(LIBS) -o $@
	@$(SIZE) -A $@ | awk '$$1 ~ /^\.(text|rodata|data|bss)$$/ { printf "ps1.mk: %s %d bytes\n", $$1, $$2 }'
	@$(NM) $@ > $(BUILD)/amberlith.symbols; \
	at() { echo $$((0x$$(awk -v s=$$1 '$$3 == s { print $$1 }' $(BUILD)/amberlith.symbols))); }; \
	heap=$$(( $$(at __stack_bottom) - $$(at __heap_start) )); \
	echo "ps1.mk: the heap has $$heap bytes between the program and the stack, of the $(FITS) it needs"; \
	[ $$heap -ge $(FITS) ] || { echo "ps1.mk: the heap's $$heap bytes are under $(FITS)" >&2; exit 1; }

# The PS-X EXE the BIOS loads: its header, then the program from 0x80010000
$(TARGET): $(BUILD)/amberlith.elf tools/ps1-exe.py
	python3 tools/ps1-exe.py $< $@

clean:
	rm -rf $(BUILD)

-include $(OBJECTS:.o=.d)
