// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

// The internet addresses of POSIX's sockets, for the engine to compile on the PS1, which has no
// network (sys/socket.h beside it).

#pragma once

#include <stdint.h>
#include <sys/socket.h>

typedef uint16_t in_port_t;
typedef uint32_t in_addr_t;

struct in_addr {
    in_addr_t s_addr;
};

struct sockaddr_in {
    sa_family_t sin_family;
    in_port_t sin_port;
    struct in_addr sin_addr;
    unsigned char sin_zero[8];
};

#define IPPROTO_TCP 6
#define IPPROTO_UDP 17
#define INADDR_ANY ((in_addr_t)0x00000000)
#define INADDR_LOOPBACK ((in_addr_t)0x7F000001)

// The R3000A is little-endian: network order is the bytes swapped.
static inline uint16_t htons(uint16_t value) {
    return (uint16_t)((value << 8) | (value >> 8));
}
static inline uint16_t ntohs(uint16_t value) {
    return htons(value);
}
static inline uint32_t htonl(uint32_t value) {
    return __builtin_bswap32(value);
}
static inline uint32_t ntohl(uint32_t value) {
    return htonl(value);
}
