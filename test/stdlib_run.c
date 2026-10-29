// Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
// SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
//
// Calls the <stdlib.h> function that its argument names; test/CMakeLists.txt checks how the program ends.  Built as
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

int main(int argc, char** argv)
{
  if (argc != 2) return EXIT_FAILURE;
  if (strcmp(argv[1], "abort") == 0) abort();
  if (strcmp(argv[1], "exit") == 0) exit(3);
  if (strcmp(argv[1], "_Exit") == 0) _Exit(4);
  return EXIT_FAILURE;
}
