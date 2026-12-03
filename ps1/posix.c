// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

// What newlib leaves to the system, on the PS1 (docs/PS1.md), under the names newlib's MIPS build
// calls them by, without the underscore: standard output and error go to the BIOS's TTY, the heap
// grows from the program's end up to the stack, and the program's end is the BIOS's exit. There are
// no files, folders, threads or sockets here, so every call for one fails with ENOSYS, which the
// engine says in its report; the declarations of folders and sockets are ps1/include's.

#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <sys/dirent.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/times.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#include "bios.h"

// From ps1/exe.ld: where the zeroed data ends, and where the stack's 64 KiB start.
extern char __heap_start[];
extern char __stack_bottom[];

static struct {
    char *brk;
} g_posix;

ssize_t write(int file, const void *bytes, size_t count) {
    if (file != 1 && file != 2) {
        errno = EBADF;
        return -1;
    }
    const unsigned char *const from = bytes;
    for (size_t i = 0; i < count; ++i) {
        Ps1BiosPutchar(from[i]);
    }
    return (ssize_t)count;
}

void *sbrk(ptrdiff_t change) {
    if (g_posix.brk == nullptr) {
        g_posix.brk = __heap_start;
    }
    if (change > __stack_bottom - g_posix.brk || change < __heap_start - g_posix.brk) {
        errno = ENOMEM;
        return (void *)-1;
    }
    char *const before = g_posix.brk;
    g_posix.brk += change;
    return before;
}

[[noreturn]] void _exit(int code) {
    Ps1BiosExit(code);
    while (true) {
    }
}

int fstat(int file, struct stat *status) {
    if (file < 0 || file > 2) {
        errno = EBADF;
        return -1;
    }
    *status = (struct stat){ .st_mode = S_IFCHR };
    return 0;
}

int isatty(int file) {
    if (file < 0 || file > 2) {
        errno = EBADF;
        return 0;
    }
    return 1;
}

pid_t getpid(void) {
    return 1;
}

int kill(pid_t process, int signal) {
    errno = ENOSYS;
    return -1;
}

ssize_t read(int file, void *bytes, size_t count) {
    errno = ENOSYS;
    return -1;
}

int open(const char *path, int flags, ...) {
    errno = ENOSYS;
    return -1;
}

int close(int file) {
    if (file >= 0 && file <= 2) {
        return 0;
    }
    errno = EBADF;
    return -1;
}

off_t lseek(int file, off_t offset, int whence) {
    errno = ENOSYS;
    return -1;
}

int stat(const char *path, struct stat *status) {
    errno = ENOSYS;
    return -1;
}

int unlink(const char *path) {
    errno = ENOSYS;
    return -1;
}

int link(const char *from, const char *to) {
    errno = ENOSYS;
    return -1;
}

int gettimeofday(struct timeval *restrict now, void *restrict zone) {
    errno = ENOSYS;
    return -1;
}

clock_t times(struct tms *spent) {
    errno = ENOSYS;
    return (clock_t)-1;
}

int mkdir(const char *path, mode_t mode) {
    errno = ENOSYS;
    return -1;
}

int rmdir(const char *path) {
    errno = ENOSYS;
    return -1;
}

DIR *opendir(const char *path) {
    errno = ENOSYS;
    return nullptr;
}

struct dirent *readdir(DIR *directory) {
    errno = EBADF;
    return nullptr;
}

int closedir(DIR *directory) {
    errno = EBADF;
    return -1;
}

int clock_gettime(clockid_t clock, struct timespec *now) {
    errno = ENOSYS;
    return -1;
}

int nanosleep(const struct timespec *wanted, struct timespec *left) {
    errno = ENOSYS;
    return -1;
}

int pthread_create(pthread_t *thread, const pthread_attr_t *attributes, void *(*start)(void *),
                   void *argument) {
    return ENOSYS;
}

int pthread_join(pthread_t thread, void **value) {
    return ENOSYS;
}

int pthread_key_create(pthread_key_t *key, void (*destructor)(void *)) {
    return ENOSYS;
}

int pthread_key_delete(pthread_key_t key) {
    return ENOSYS;
}

int pthread_setspecific(pthread_key_t key, const void *value) {
    return ENOSYS;
}

int pthread_mutex_lock(pthread_mutex_t *mutex) {
    return ENOSYS;
}

int pthread_mutex_unlock(pthread_mutex_t *mutex) {
    return ENOSYS;
}

int socket(int domain, int type, int protocol) {
    errno = ENOSYS;
    return -1;
}
