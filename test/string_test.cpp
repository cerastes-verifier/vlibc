// Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
// SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
//
// The <string.h> tests: each runs a case of string_run.c or string_standard.c, which are compiled as C or as C++.

#include "string_run.h"

#include <gtest/gtest.h>

TEST(string, vlibc_strlen)
{
    run_vlibc_strlen();
}

TEST(string, vlibc_memcpy)
{
    run_vlibc_memcpy();
}

TEST(string, vlibc_memcmp)
{
    run_vlibc_memcmp();
}

TEST(string, vlibc_strcmp)
{
    run_vlibc_strcmp();
}

TEST(string, vlibc_strcpy)
{
    run_vlibc_strcpy();
}

TEST(string, vlibc_memset)
{
    run_vlibc_memset();
}

TEST(string, standard)
{
    run_standard();
}
