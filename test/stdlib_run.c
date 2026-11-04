// Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
// SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
//
// Calls the <stdlib.h> function that its argument names; test/CMakeLists.txt checks how the program ends (the malloc
// family: with exit status 0, after the checks below).  Built as
// C and as C++, through <vlibc/stdlib.h> and (VLIBC_TEST_SHIM) through the shim directory.  EXIT_FAILURE comes from the
// platform's <stdlib.h>, which vlibc's header must include.

#ifdef VLIBC_TEST_SHIM
#  include <stdlib.h>
#  ifndef VLIBC_STDLIB_H
#    error "<stdlib.h> did not reach vlibc's shim"
#  endif
#else
#  include <vlibc/stdlib.h>
#endif

#include <string.h>

// malloc: an allocation written and read back (the result is cast: C++ has no implicit conversion from void*).
static int run_malloc(void)
{
  int *p = (int *)malloc(sizeof(int));
  if (p == NULL) return EXIT_FAILURE;
  *p = 42;
  int ok = *p == 42;
  free(p);
  return ok ? 0 : EXIT_FAILURE;
}

// calloc: an allocation whose every element is zero, then written and read back.
static int run_calloc(void)
{
  enum { count = 4 };
  int *p = (int *)calloc(count, sizeof(int));
  if (p == NULL) return EXIT_FAILURE;
  int ok = 1;
  for (int i = 0; i < count; ++i)
    if (p[i] != 0) ok = 0;
  p[count - 1] = 7;
  if (p[count - 1] != 7) ok = 0;
  free(p);
  return ok ? 0 : EXIT_FAILURE;
}

// free: free(NULL) does nothing (C23 7.24.3.3).
static int run_free_null(void)
{
  free(NULL);
  return 0;
}

int main(int argc, char** argv)
{
  if (argc != 2) return EXIT_FAILURE;
  if (strcmp(argv[1], "abort") == 0) abort();
  if (strcmp(argv[1], "exit") == 0) exit(3);
  if (strcmp(argv[1], "_Exit") == 0) _Exit(4);
  if (strcmp(argv[1], "malloc") == 0) return run_malloc();
  if (strcmp(argv[1], "calloc") == 0) return run_calloc();
  if (strcmp(argv[1], "free_null") == 0) return run_free_null();
  return EXIT_FAILURE;
}
