// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "check.h"

/// Maps a float onto the integer whose ordering matches the float's, so that subtracting two of
/// them counts the representable values between the originals. Negatives are mirrored, which is
/// what makes -0.0 and +0.0 land one apart rather than a whole sign bit apart.
static uint32_t OrderedBits(float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    if ((bits & 0x80000000u) != 0u) {
        return 0x80000000u - (bits & 0x7FFFFFFFu);
    }
    return bits + 0x80000000u;
}

uint32_t CheckFloatUlpDistance(float produced, float expected) {
    if (isnan(produced) || isnan(expected)) {
        return UINT32_MAX;
    }
    if (produced == expected) {
        return 0u;
    }
    // An infinity is only equal to the same infinity, which the line above already settled.
    // Without this, an infinity would measure one step from the largest finite float, because
    // that is where it sits in the ordering below.
    if (isinf(produced) || isinf(expected)) {
        return UINT32_MAX;
    }

    const uint32_t a = OrderedBits(produced);
    const uint32_t b = OrderedBits(expected);
    return a > b ? a - b : b - a;
}

/// The distance between neighbouring representable values at @p value, which is what a unit in
/// the last place means.
///
/// Measured on the side away from zero. At a power of two the two sides differ by a factor of
/// two, and taking the larger is the conservative choice: a budget of three units then allows
/// three of the wider steps in either direction, which is no tighter than any reading of the
/// specification, and so cannot turn a machine that is inside its budget into a failure.
///
/// Made from the exponent's bits, a step of one in the last of the 23 fraction bits, rather than
/// with nextafterf toward INFINITY: where the compiler's float has no infinity (the EE's), INFINITY
/// is the largest value, 0x7FFFFFFF, which an IEEE nextafterf takes for a NaN and adds, so every
/// step came out huge and every error zero.
static float UnitInTheLastPlace(float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    const uint32_t exponent = (bits >> 23) & 0xFFu;
    if (exponent == 0u) {
        // Zero and the denormals share the smallest normal's step: the smallest positive value.
        return FLT_TRUE_MIN;
    }
    // 2^(exponent - 127 - 23): a normal float's exponent field of exponent - 23 from 24 on, at
    // most 2^104 for 254, or 2^105 where 255 is a number (the EE); below that, a denormal's single
    // bit.
    const uint32_t step_bits = exponent > 23u ? (exponent - 23u) << 23 : 1u << (exponent - 1u);
    float step;
    memcpy(&step, &step_bits, sizeof(step));
    return step;
}

float CheckFloatUlpError(float produced, float expected) {
    if (isnan(produced) || isnan(expected)) {
        return INFINITY;
    }
    if (produced == expected) {
        return 0.0f;
    }
    if (isinf(produced) || isinf(expected)) {
        return INFINITY;
    }
    const float difference = produced - expected;
    const float magnitude = difference < 0.0f ? -difference : difference;
    return magnitude / UnitInTheLastPlace(expected);
}

bool CheckFloatUlp(float produced, float expected, float ulps) {
    return CheckFloatUlpError(produced, expected) <= ulps;
}

bool CheckFloatAbs(float produced, float expected, float limit) {
    if (isnan(produced) || isnan(expected)) {
        return false;
    }
    if (produced == expected) {
        return true;
    }
    if (isinf(produced) || isinf(expected)) {
        return false;
    }
    const float difference = produced - expected;
    return (difference < 0.0f ? -difference : difference) <= limit;
}

bool CheckChannel(uint8_t produced, uint8_t expected, uint8_t threshold) {
    const int difference = (int)produced - (int)expected;
    const int magnitude = difference < 0 ? -difference : difference;
    return magnitude <= (int)threshold;
}
