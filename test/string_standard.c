// Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
// SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
//
// The case of the standard names, in a translation unit of its own: it includes the same header as string_run.c (so a
// program of two translation units that both include <vlibc/string.h>, with its inline helpers, must compile and link)
// and calls the six standard names, which are the platform's functions under vlibc's contracts: directly (in C on
// macOS, memcpy, memset and strcpy are the SDK's fortify macros) and through pointers.

#ifdef VLIBC_TEST_SHIM
#include <string.h>
#ifndef VLIBC_STRING_H
#error "<string.h> did not reach vlibc's shim"
#endif
#else
#include <vlibc/string.h>
#endif

#include <stdlib.h>

#include "check.h"
#include "string_run.h"

void run_standard(void)
{
    // strlen
    CHECK_EQ_SIZE(strlen(""), 0U);
    CHECK_EQ_SIZE(strlen("abc"), 3U);
    CHECK_EQ_SIZE(strlen("a\x80\xFF"), 3U);

    // memcpy: the bytes include a zero and bytes of 0x80 and above
    unsigned char* src = (unsigned char*)malloc(5U);
    unsigned char* dst = (unsigned char*)malloc(5U);
    CHECK(src != NULL && dst != NULL);
    src[0] = 0x01U;
    src[1] = 0x00U;
    src[2] = 0x80U;
    src[3] = 0xFFU;
    src[4] = 0x7FU;
    CHECK_EQ_PTR(memcpy(dst, src, 5U), (void*)dst);
    CHECK(dst[0] == 0x01U && dst[1] == 0x00U && dst[2] == 0x80U && dst[3] == 0xFFU && dst[4] == 0x7FU);

    // memcmp: the sign is that of the bytes as unsigned char
    CHECK_EQ_INT(memcmp(src, dst, 5U), 0);
    CHECK_EQ_INT(memcmp(src, dst, 0U), 0);
    dst[2] = 0x7FU;
    CHECK(memcmp(src, dst, 5U) > 0);
    CHECK(memcmp(dst, src, 5U) < 0);
    CHECK_EQ_INT(memcmp(src, dst, 2U), 0);

    // memset: the byte is c converted to unsigned char
    CHECK_EQ_PTR(memset(dst, 0x1FF, 5U), (void*)dst);
    CHECK(dst[0] == 0xFFU && dst[4] == 0xFFU);
    CHECK_EQ_PTR(memset(dst, -1, 5U), (void*)dst);
    CHECK(dst[0] == 0xFFU && dst[4] == 0xFFU);
    CHECK_EQ_PTR(memset(dst, 256, 5U), (void*)dst);
    CHECK(dst[0] == 0x00U && dst[4] == 0x00U);
    CHECK_EQ_PTR(memset(dst, 0x80, 3U), (void*)dst);
    CHECK(dst[0] == 0x80U && dst[2] == 0x80U && dst[3] == 0x00U);
    free(src);
    free(dst);

    // strcmp
    CHECK_EQ_INT(strcmp("abc", "abc"), 0);
    CHECK(strcmp("abc", "abcd") < 0);
    CHECK(strcmp("abcd", "abc") > 0);
    CHECK(strcmp("\x80", "\x7F") > 0);
    CHECK_EQ_INT(strcmp("", ""), 0);

    // strcpy into an exact-fit destination
    char* text = (char*)malloc(4U);
    CHECK(text != NULL);
    CHECK_EQ_PTR(strcpy(text, "a\xFF"), text);
    CHECK(text[0] == 'a' && (unsigned char)text[1] == 0xFFU && text[2] == '\0');
    CHECK_EQ_INT(strcmp(text, "a\xFF"), 0);
    CHECK_EQ_SIZE(strlen(text), 2U);
    free(text);

    // Each name through a pointer, so that the call reaches the platform's function and not a compiler's folding of
    // it: the names link, and none of them is vlibc's.
    size_t (*volatile length)(const char*) = strlen;
    void* (*volatile copy)(void*, const void*, size_t) = memcpy;
    int (*volatile compare)(const void*, const void*, size_t) = memcmp;
    int (*volatile compare_strings)(const char*, const char*) = strcmp;
    char* (*volatile copy_string)(char*, const char*) = strcpy;
    void* (*volatile fill)(void*, int, size_t) = memset;
    CHECK(length != vlibc_strlen && copy != vlibc_memcpy && compare != vlibc_memcmp);
    CHECK(compare_strings != vlibc_strcmp && copy_string != vlibc_strcpy && fill != vlibc_memset);
    char* buffer = (char*)malloc(4U);
    char* other = (char*)malloc(4U);
    CHECK(buffer != NULL && other != NULL);
    CHECK_EQ_PTR(fill(buffer, 0x80, 3U), buffer);
    buffer[3] = '\0';
    CHECK_EQ_SIZE(length(buffer), 3U);
    CHECK_EQ_PTR(copy_string(other, buffer), other);
    CHECK_EQ_INT(compare_strings(buffer, other), 0);
    CHECK_EQ_PTR(copy(other, "ab", 3U), other);
    CHECK(compare(buffer, other, 1U) > 0);  // 0x80 > 'a' as unsigned char
    CHECK(compare_strings(other, buffer) < 0);
    free(other);
    free(buffer);
}
