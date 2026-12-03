// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

// The folder listing newlib leaves to each system, which the PS1 has none of (docs/PS1.md): enough
// of POSIX's for the engine to compile, and calls that fail with ENOSYS (ps1/posix.c).

#pragma once

#include <sys/types.h>

typedef struct Ps1Directory DIR;

struct dirent {
    ino_t d_ino;
    char d_name[256];
};

DIR *opendir(const char *path);
struct dirent *readdir(DIR *directory);
int closedir(DIR *directory);
