// Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
// SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
//
// vlibc's <string.h> functions (cerastes milestone M4.6; decisions 0046 and 0048): vlibc_strlen, vlibc_memcpy,
// vlibc_memcmp, vlibc_strcmp, vlibc_strcpy and vlibc_memset, each as C23 7.26 says of its standard name, for every
// argument C23 allows, under the contracts of <vlibc/string.h>.  Nothing here defines, aliases or interposes a
// standard name.
//
// This file is for cerastes to verify, so it keeps to what cerastes reads:
// - index loops over a size_t index declared before the loop (an annotation is read before the loop's own declarations
//   exist, so a loop never declares its index); no pointer stepping, pointer difference or word-at-a-time access, no
//   goto, no recursion, and no call of a platform function;
// - a void* parameter is converted once, at the top of its function, to char* or const char* (plain char: cerastes
//   reads a byte range as plain char), and only that pointer is used after it, as the result too;
// - no conversion changes a value (cerastes has no wrapping conversion: its record 0022 item 7), so the unsigned char
//   of a byte (memcmp, strcmp) and the byte that memset stores are computed with arithmetic;
// - no return inside a loop: each loop's condition carries its exit, and each function returns once, at its end.
// The parameters have the header's names, which its contracts use.  The comment above each loop says what holds at its
// head, and the CERASTES_INVARIANT and CERASTES_DECREASES after it say it to cerastes (they expand to nothing in an
// ordinary compiler; <vlibc/string.h> includes <cerastes.h> and declares the helper functions they name).
//
// Plain char holds -128 to 127 on every target vlibc supports (Linux x86-64, macOS arm64).  Where it were unsigned, the
// code would still be correct C, but memset's store of a byte of 128 or more would be a conversion that changes a value.

#include <vlibc/string.h>

#include <stddef.h>

size_t vlibc_strlen(const char* __s)
{
    size_t i = 0U;

    // i <= strlen(s) (no s[k] with k < i is zero)
    CERASTES_INVARIANT(i <= cerastes_strlen(__s))
    CERASTES_DECREASES(cerastes_strlen(__s) - i)
    while (__s[i] != '\0')
    {
        ++i;
    }

    return i;
}

void* vlibc_memcpy(void* __dest, const void* __src, size_t __n)
{
    char* dest = (char*)__dest;
    const char* src = (const char*)__src;

    size_t i = 0U;

    // i <= n, and dest[k] == src[k] for every k < i
    CERASTES_INVARIANT(i <= __n && cerastes_forall(__vlibc_byte_same, dest, src, (size_t)0, i))
    CERASTES_DECREASES(__n - i)
    while (i < __n)
    {
        dest[i] = src[i];
        ++i;
    }

    return dest;
}

int vlibc_memcmp(const void* __s1, const void* __s2, size_t __n)
{
    const char* s1 = (const char*)__s1;
    const char* s2 = (const char*)__s2;
    size_t i = 0U;

    // i <= n, and s1[k] == s2[k] for every k < i
    CERASTES_INVARIANT(i <= __n && cerastes_forall(__vlibc_byte_same, s1, s2, (size_t)0, i))
    CERASTES_DECREASES(__n - i)
    while (i < __n && s1[i] == s2[i])
    {
        ++i;
    }

    int result = 0;

    if (i < __n)
    {
        // the first bytes that differ decide, as unsigned char (C23 7.26.4p1): a negative char's is its value + 256
        int a = s1[i];
        int b = s2[i];

        if (a < 0)
        {
            a += 256;
        }

        if (b < 0)
        {
            b += 256;
        }

        result = a - b;
    }

    return result;
}

int vlibc_strcmp(const char* __s1, const char* __s2)
{
    size_t i = 0U;

    // i <= strlen(s1) and i <= strlen(s2), and s1[k] == s2[k] for every k < i (so s1[k] != 0)
    CERASTES_INVARIANT(i <= cerastes_strlen(__s1) && i <= cerastes_strlen(__s2) && cerastes_forall(__vlibc_byte_same, __s1, __s2, (size_t)0, i))
    CERASTES_DECREASES(cerastes_strlen(__s1) - i)
    while (__s1[i] != '\0' && __s1[i] == __s2[i])
    {
        ++i;
    }

    // s1[i] and s2[i] differ, or both end their strings: they decide, as unsigned char (C23 7.26.4p1)
    int a = __s1[i];
    int b = __s2[i];

    if (a < 0)
    {
        a += 256;
    }

    if (b < 0)
    {
        b += 256;
    }

    return a - b;
}

char* vlibc_strcpy(char* __dest, const char* __src)
{
    size_t i = 0U;

    // i <= strlen(src), and dest[k] == src[k] for every k < i
    CERASTES_INVARIANT(i <= cerastes_strlen(__src) && cerastes_forall(__vlibc_byte_same, __dest, __src, (size_t)0, i))
    CERASTES_DECREASES(cerastes_strlen(__src) - i)
    while (__src[i] != '\0')
    {
        __dest[i] = __src[i];
        ++i;
    }

    __dest[i] = '\0';
    return __dest;
}

void* vlibc_memset(void* __s, int __c, size_t __n)
{
    char* s = (char*)__s;

    // c converted to unsigned char (C23 7.26.6.1p2) is c modulo 256, in 0 .. 255; % truncates toward zero, so the
    // remainder of a negative c is in -255 .. 0 and takes 256 more.  No int overflows, INT_MIN included.
    int byte = __c % 256;

    if (byte < 0)
    {
        byte += 256;
    }

    // the plain char that holds that byte: a byte of 128 or more is its value - 256
    if (byte > 127)
    {
        byte -= 256;
    }

    const char value = (char)byte;

    size_t i = 0U;

    // i <= n, and s[k] == value for every k < i (value is the byte the contract names)
    CERASTES_INVARIANT(i <= __n && cerastes_forall(__vlibc_byte_is, s, __c, i))
    CERASTES_DECREASES(__n - i)
    while (i < __n)
    {
        s[i] = value;
        ++i;
    }

    return s;
}
