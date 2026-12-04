# SPDX-FileCopyrightText: Copyright (c) 2020 Jakub Czekanski
# SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
# SPDX-License-Identifier: MIT
#
# ps1-tests' cpu/code-in-io's code.s: the two words the program copies to each address it asks
# about and calls there, a function that returns.

    .set noreorder
    .text
    .globl testCode
    .type testCode, @object
testCode:
    jr      $ra
    nop
    .size testCode, . - testCode
