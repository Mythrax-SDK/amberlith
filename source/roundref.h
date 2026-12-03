// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

// floor and ceil for the references' inner loops, exact for every double, with no call into the
// C library, and a code's double and a double's code with as few conversions: the PS3's newlib
// makes each floor a call that moves the value through memory, the PPU converts between integers
// and doubles through memory too, and the Wimsy references do both billions of times. Rounding is to nearest, every machine's default, and
// a double is evaluated as a double (FLT_EVAL_METHOD 0), which the additions below rely on.

#pragma once

#include <float.h>
#include <math.h>
#include <stdint.h>

#if !defined(FLT_EVAL_METHOD) || FLT_EVAL_METHOD != 0
#error "roundref.h needs doubles evaluated as doubles (FLT_EVAL_METHOD 0)"
#endif

/// floor(@p x), the same double for every input: ±0 and the integers are themselves, NaN and the
/// infinities too. Under 2^51 in size, adding 2^52 + 2^51 and taking it away rounds to the nearest
/// integer, one step down when that went up; larger values go to the C library's floor, never met.
static inline double RefFloor(double x) {
    if (fabs(x) < 2251799813685248.0) {
        if (x == 0.0) {
            return x;
        }
        const double rounded = (x + 6755399441055744.0) - 6755399441055744.0;
        return rounded > x ? rounded - 1.0 : rounded;
    }
    return floor(x);
}

/// ceil(@p x), the same double for every input, -0 for a value between -1 and 0 included: minus the
/// floor of minus it.
static inline double RefCeil(double x) {
    return -RefFloor(-x);
}

/// @p code, 0 to 255, as a double: looked up, where a conversion from an integer goes through
/// memory on the PPU.
static inline double RefCodeDouble(uint8_t code) {
#define REF_CODE_4(n) (n), (n) + 1, (n) + 2, (n) + 3
#define REF_CODE_16(n) REF_CODE_4(n), REF_CODE_4((n) + 4), REF_CODE_4((n) + 8), REF_CODE_4((n) + 12)
#define REF_CODE_64(n)                                                                             \
    REF_CODE_16(n), REF_CODE_16((n) + 16), REF_CODE_16((n) + 32), REF_CODE_16((n) + 48)
    static const double CODES[256] = { REF_CODE_64(0), REF_CODE_64(64), REF_CODE_64(128),
                                       REF_CODE_64(192) };
#undef REF_CODE_64
#undef REF_CODE_16
#undef REF_CODE_4
    return CODES[code];
}

/// (uint8_t)RefFloor(@p value): for a value from 0 up to 256, where the floor of a value that is
/// not negative is its truncation, one conversion; anywhere else the floor's own.
static inline uint8_t RefFloorCode(double value) {
    return value >= 0.0 && value < 256.0 ? (uint8_t)(uint32_t)value : (uint8_t)RefFloor(value);
}

/// (uint8_t)RefCeil(@p value): for a value from 0 up to 255, its truncation and one more when
/// that is below it; anywhere else the ceiling's own.
static inline uint8_t RefCeilCode(double value) {
    if (value >= 0.0 && value < 255.0) {
        const uint8_t below = (uint8_t)(uint32_t)value;
        return (uint8_t)(below + (RefCodeDouble(below) < value ? 1u : 0u));
    }
    return (uint8_t)RefCeil(value);
}
