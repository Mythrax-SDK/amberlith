// SPDX-FileCopyrightText: Copyright 2014 ps2autotests project contributors
// SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
// SPDX-License-Identifier: ISC

// ps2autotests' tests/cpu/ee/branchdelay.cpp (97469ff) in this program's C (docs/Autotests.md,
// "The port"). The suite's notice is in ps2/autotests/LICENSE.md. "jalr: non-ra" prints the jalr's
// return address, which is where the suite's build laid the code out: the judge holds it to this
// build's, the jalr's own address plus 8 (AtDerive).

#include <stdint.h>
#include <tamtypes.h>

#include <stdio.h>

#include "../autotests.h"

[[gnu::noinline]] static void test_beq(void) {
    int result = -1;

    // This is technically not valid MIPS anyway.
    // But it seems to always take target 2?
    asm volatile (
        ".set push\n"
        ".set    noreorder\n"

        "li      $8, 0\n"
        "beq     $8, $8, target1_%=\n"
        "beq     $8, $8, target2_%=\n"
        "beq     $8, $8, target3_%=\n"
        "beq     $8, $8, target4_%=\n"
        "nop\n"

        "target1_%=:\n"
        "li      %0, 1\n"
        "j       skip_%=\n"
        "nop\n"

        "target2_%=:\n"
        "li      %0, 2\n"
        "j       skip_%=\n"
        "nop\n"

        "target3_%=:\n"
        "li      %0, 3\n"
        "j       skip_%=\n"
        "nop\n"

        "target4_%=:\n"
        "li      %0, 4\n"
        "j       skip_%=\n"
        "nop\n"

        "skip_%=:\n"
        ".set pop\n"

        : "+r"(result) : : "$8"
    );

    AtPrintf("beq: delay branch: %08x\n", result);
}

[[gnu::noinline]] static void test_jal(void) {
    int result = -1;

    asm volatile (
        ".set push\n"
        ".set    noreorder\n"

        "move    $10, $31\n"
        "li      $8, 0\n"
        "jal     target2_%=\n"
        "li      $31, 2\n"

        "target1_%=:\n"
        "li      %0, 1\n"
        "j       skip_%=\n"
        "nop\n"

        "target2_%=:\n"
        "move    %0, $31\n"

        "skip_%=:\n"
        "move    $31, $10\n"
        ".set pop\n"

        : "+r"(result) : : "$8", "$10"
    );

    AtPrintf("jal: ra order: %08x\n", result);
}

[[gnu::noinline]] static void test_jalr_clobber(void) {
    register int result = -1;

    asm volatile (
        ".set push\n"
        ".set noreorder\n"

        "move    $10, $31\n"
        "la      $8, target2_%=\n"
        "jalr    $8\n"
        "ori     $8, $0, 5\n"
        "nop\n"

        "target1_%=:\n"
        "li      %0, 1\n"
        "j       skip_%=\n"
        "nop\n"

        "target2_%=:\n"
        "li      %0, 2\n"

        "skip_%=:\n"
        "move    $31, $10\n"

        ".set    reorder\n"
        ".set pop\n"
        : "+r"(result) : : "$8", "$10"
    );

    AtPrintf("jalr: clobber rs: %08x\n", result);
}

[[gnu::noinline]] static void test_jalr(void) {
    u32 site = 0;
    int result = -1;

    asm volatile (
        ".set push\n"
        ".set noreorder\n"

        "move    $10, $31\n"
        "la      $8, target2_%=\n"
        "jalr    $8\n"
        "li      $31, 2\n"

        "target1_%=:\n"
        "li      %0, 1\n"
        "j       skip_%=\n"
        "nop\n"

        "target2_%=:\n"
        "move    %0, $31\n"

        "skip_%=:\n"
        "move    $31, $10\n"
        ".set pop\n"

        : "+r"(result) : : "$8", "$10"
    );

    AtPrintf("jalr: ra order: %08x\n", result);

    result = -1;

    asm volatile (
        ".set push\n"
        ".set noreorder\n"

        "la      %1, jalr_%=\n"
        "move    $10, $31\n"
        "la      $9, target2_%=\n"
        "jalr_%=:\n"
        "jalr    %0, $9\n"
        "nop\n"

        "target1_%=:\n"
        "j       skip_%=\n"
        "nop\n"

        "target2_%=:\n"
        "nop\n"

        "skip_%=:\n"
        "move    $31, $10\n"
        ".set pop\n"

        : "+r"(result), "=&r"(site) : : "$9", "$10"
    );

    AtPrintf("jalr: non-ra: %08x\n", result);
    char derived[16];
    snprintf(derived, sizeof(derived), "%08x", (unsigned)(site + 8u));
    AtDerive("jalr: non-ra: ", derived);

    result = -1;

    asm volatile (
        ".set push\n"
        ".set noreorder\n"

        "move    $10, $31\n"
        "la      $9, target2_%=\n"
        "jalr    %0, $9\n"
        "li      %0, 1\n"

        "target1_%=:\n"
        "j       skip_%=\n"
        "nop\n"

        "target2_%=:\n"
        "nop\n"

        "skip_%=:\n"
        "move    $31, $10\n"
        ".set pop\n"

        : "+r"(result) : : "$9", "$10"
    );

    AtPrintf("jalr: non-ra order: %08x\n", result);

    result = -1;

    asm volatile (
        ".set push\n"
        ".set noreorder\n"

        "move    $10, $31\n"
        "la      $8, target2_%=\n"
        // jalr $8, $8, which GAS refuses (rd the same as rs), as its word, the one the suite's
        // branchdelay.elf holds
        ".word 0x01004009\n"
        "nop\n"

        "target1_%=:\n"
        "li      %0, 1\n"
        "j       skip_%=\n"
        "nop\n"

        "target2_%=:\n"
        "li      %0, 2\n"

        "skip_%=:\n"
        "move    $31, $10\n"
        ".set pop\n"

        : "+r"(result) : : "$8", "$10"
    );

    AtPrintf("jalr: rs/rd match: %08x\n", result);

    test_jalr_clobber();
}

[[gnu::noinline]] static void test_bltzal(void) {
    int result = -1;

    asm volatile (
        ".set push\n"
        ".set    noreorder\n"

        "move    $10, $31\n"
        "subu    $8, $0, 1\n"
        "bltzal  $8, target2_%=\n"
        "li      $31, 2\n"

        "target1_%=:\n"
        "li      %0, 1\n"
        "j       skip_%=\n"
        "nop\n"

        "target2_%=:\n"
        "move    %0, $31\n"

        "skip_%=:\n"
        "move    $31, $10\n"
        ".set pop\n"

        : "+r"(result) : : "$8", "$10"
    );

    AtPrintf("bltzal: ra order: %08x\n", result);

    result = -1;

    asm volatile (
        ".set push\n"
        ".set    noreorder\n"

        "move    $10, $31\n"
        "subu    $8, $0, 1\n"
        "bltzall $8, target2_%=\n"
        "li      $31, 2\n"

        "target1_%=:\n"
        "li      %0, 1\n"
        "j       skip_%=\n"
        "nop\n"

        "target2_%=:\n"
        "move    %0, $31\n"

        "skip_%=:\n"
        "move    $31, $10\n"
        ".set pop\n"

        : "+r"(result) : : "$8", "$10"
    );

    AtPrintf("bltzall: ra order: %08x\n", result);
}

[[gnu::noinline]] static void test_bgezal(void) {
    int result = -1;

    asm volatile (
        ".set push\n"
        ".set    noreorder\n"

        "move    $10, $31\n"
        "li      $8, 0\n"
        "bgezal  $8, target2_%=\n"
        "li      $31, 2\n"

        "target1_%=:\n"
        "li      %0, 1\n"
        "j       skip_%=\n"
        "nop\n"

        "target2_%=:\n"
        "move    %0, $31\n"

        "skip_%=:\n"
        "move    $31, $10\n"
        ".set pop\n"

        : "+r"(result) : : "$8", "$10"
    );

    AtPrintf("bgezal: ra order: %08x\n", result);

    result = -1;

    asm volatile (
        ".set push\n"
        ".set    noreorder\n"

        "move    $10, $31\n"
        "li      $8, 0\n"
        "bgezall $8, target2_%=\n"
        "li      $31, 2\n"

        "target1_%=:\n"
        "li      %0, 1\n"
        "j       skip_%=\n"
        "nop\n"

        "target2_%=:\n"
        "move    %0, $31\n"

        "skip_%=:\n"
        "move    $31, $10\n"
        ".set pop\n"

        : "+r"(result) : : "$8", "$10"
    );

    AtPrintf("bgezall: ra order: %08x\n", result);
}

void AtCpuEeBranchdelay(void) {
    AtPrintf("-- TEST BEGIN\n");

    // Let's not bother trying to pass this one.
    test_beq();

    test_jal();
    test_jalr();
    test_bltzal();
    test_bgezal();

    AtPrintf("-- TEST END\n");
}
