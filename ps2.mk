# SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The PS2's frontend (docs/Frontends.md, docs/PS2.md): the engine and the libc family's cases, as
# every frontend compiles them (source/portable.txt), with ps2/'s own, into an EE program in C23:
# amberlith.elf, which an emulator boots and a console starts from a launcher.
#   make -f ps2.mk             with PS2SDK set, as ps2dev's release sets it

ifeq ($(strip $(PS2SDK)),)
$(error Set PS2SDK first, e.g. export PS2DEV=/usr/local/ps2dev PS2SDK=$$PS2DEV/ps2sdk)
endif

PS2DEV  ?= $(PS2SDK)/..
BUILD   := build-ps2
CC      := $(PS2DEV)/ee/bin/mips64r5900el-ps2-elf-gcc
STRIP   := $(PS2DEV)/ee/bin/mips64r5900el-ps2-elf-strip

# The version and the build as the console's Makefile names them (docs/Versions.md)
APP_VERSION := $(strip $(shell cat VERSION))
APP_BUILD   := $(strip $(shell git describe --tags --match 'v[0-9]*' --always --dirty 2>/dev/null || echo unknown))
APP_HASH    := $(strip $(shell git describe --always --dirty --abbrev=7 --exclude='*' 2>/dev/null || echo unknown))

# The EE's R5900 as ps2sdk's rules build every program: no small-data section, which its link
# script has no room for
ARCH    := -G0 -ffunction-sections -fdata-sections
SOURCES := $(shell grep -v '^\#' source/portable.txt) ps2/platform_ps2.c ps2/frontend.c \
           $(wildcard ps2/autotests/*.c ps2/autotests/cpu/*.c)
OBJECTS := $(patsubst %.c,$(BUILD)/%.o,$(SOURCES))
# ps2sdk's headers as the system's: C23 holds this program's code, not theirs
CFLAGS  := -std=gnu23 -O2 -g -Wall -Wextra -Werror -Wno-unused-parameter -MMD -MP $(ARCH) -D_EE \
           -Isource -Ips2 -isystem $(PS2SDK)/ee/include -isystem $(PS2SDK)/common/include \
           -DAMBERLITH_VERSION='"$(APP_VERSION)"' -DAMBERLITH_BUILD='"$(APP_BUILD)"' \
           -DAMBERLITH_HASH='"$(APP_HASH)"'
LDFLAGS := -T$(PS2SDK)/ee/startup/linkfile -L$(PS2SDK)/ee/lib -Wl,-zmax-page-size=128 \
           -Wl,--gc-sections -Wl,-Map,$(BUILD)/amberlith.map
LIBS    := -ldebug -lm

.PHONY: all clean disc
all: $(BUILD)/AMBERLITH.ELF
disc: $(BUILD)/amberlith.iso

# The fractal's and the fluid demo's references round a multiply and the add after it apart, as
# their programs do; gcc in its GNU mode would fuse the two across statements, as the console's
# Makefile says for its own
$(BUILD)/source/fractalref.o: CFLAGS += -ffp-contract=off
$(BUILD)/source/demo_fluidref.o: CFLAGS += -ffp-contract=off

# The console's outputs the ported programs are judged against, which the assembler takes whole
$(BUILD)/ps2/autotests/programs.o: $(wildcard ps2/autotests/expected/*/*/*.expected)

# An object again when this file changes its flags
$(BUILD)/%.o: %.c ps2.mk
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/amberlith.elf: $(OBJECTS)
	$(CC) $(LDFLAGS) $^ $(LIBS) -o $@

# What a launcher starts: the same program without its symbols
$(BUILD)/AMBERLITH.ELF: $(BUILD)/amberlith.elf
	$(STRIP) $< -o $@

# The program on a disc (docs/PS2.md, "Its disc"): an ISO 9660 image of 2048-byte sectors holding the program as
# AMBERLIT.ELF, a name of eight and three, and the SYSTEM.CNF whose BOOT2 the boot ROM starts it by. xorriso writes
# it, its dates the commit's, so a commit makes the same image again
XORRISO   ?= xorriso
DISC_DATE := $(strip $(shell git log -1 --format=%ct 2>/dev/null || echo 0))
$(BUILD)/amberlith.iso: $(BUILD)/AMBERLITH.ELF ps2.mk
	rm -rf $(BUILD)/disc
	mkdir -p $(BUILD)/disc
	cp $< $(BUILD)/disc/AMBERLIT.ELF
	printf 'BOOT2 = cdrom0:\\AMBERLIT.ELF;1\r\nVER = 1.00\r\nVMODE = NTSC\r\n' > $(BUILD)/disc/SYSTEM.CNF
	touch -d @$(DISC_DATE) $(BUILD)/disc/AMBERLIT.ELF $(BUILD)/disc/SYSTEM.CNF
	SOURCE_DATE_EPOCH=$(DISC_DATE) $(XORRISO) -as mkisofs -quiet -iso-level 1 -V AMBERLITH -sysid PLAYSTATION \
		-o $@ $(BUILD)/disc/SYSTEM.CNF $(BUILD)/disc/AMBERLIT.ELF

clean:
	rm -rf $(BUILD)

-include $(OBJECTS:.o=.d)
