// Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
// SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
//
// The cases in string_run.c and string_standard.c, for string_test.cpp.

#ifndef VLIBC_TEST_STRING_RUN_H
#define VLIBC_TEST_STRING_RUN_H

#ifdef __cplusplus
extern "C" {
#endif

void run_vlibc_strlen(void);
void run_vlibc_memcpy(void);
void run_vlibc_memcmp(void);
void run_vlibc_strcmp(void);
void run_vlibc_strcpy(void);
void run_vlibc_memset(void);
void run_standard(void);

#ifdef __cplusplus
}
#endif

#endif  // VLIBC_TEST_STRING_RUN_H
