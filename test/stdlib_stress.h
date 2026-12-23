// Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
// SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
//
// The cases in stdlib_stress.c, for stress_test.cpp.

#ifndef VLIBC_TEST_STDLIB_STRESS_H
#define VLIBC_TEST_STDLIB_STRESS_H

#ifdef __cplusplus
extern "C" {
#endif

void run_stress(void);
void run_threads(void);

#ifdef __cplusplus
}
#endif

#endif  // VLIBC_TEST_STDLIB_STRESS_H
