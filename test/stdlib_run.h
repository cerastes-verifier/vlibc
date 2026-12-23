// Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
// SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
//
// The cases in stdlib_run.c, for stdlib_test.cpp.

#ifndef VLIBC_TEST_STDLIB_RUN_H
#define VLIBC_TEST_STDLIB_RUN_H

#ifdef __cplusplus
extern "C" {
#endif

void run_abort(void);
void run_exit(void);
void run_Exit(void);
void run_malloc(void);
void run_calloc(void);
void run_free_null(void);
void run_vlibc_malloc(void);
void run_vlibc_calloc(void);
void run_vlibc_realloc(void);
void run_vlibc_aligned_alloc(void);
void run_vlibc_free(void);
void run_vlibc_free_sized(void);
void run_vlibc_free_aligned_sized(void);
void run_vlibc_free_twice(void);
void run_vlibc_free_sized_wrong(void);
void run_vlibc_free_aligned_sized_wrong(void);
void run_vlibc_free_aligned_sized_wrong_size(void);
void run_vlibc_free_sized_aligned(void);
void run_vlibc_abort_handler(void);

#ifdef __cplusplus
}
#endif

#endif  // VLIBC_TEST_STDLIB_RUN_H
