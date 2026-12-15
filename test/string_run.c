// Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
// SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
//
// Calls the vlibc_ <string.h> function that its argument names, or (`standard`, in string_standard.c) the standard
// names; test/CMakeLists.txt checks that the program ends with exit status 0.  Each result is checked against a stated
// value and against the platform's function on the same input (for memcmp and strcmp only the sign).  Every buffer
// whose bounds matter comes from the platform's malloc at its exact size, so the sanitizer configurations catch one
// byte read or written too many.  Built as C and as C++, through <vlibc/string.h> and (VLIBC_TEST_SHIM) through the
// shim directory.  The program is two translation units that both include the header.

#ifdef VLIBC_TEST_SHIM
#include <string.h>
#ifndef VLIBC_STRING_H
#error "<string.h> did not reach vlibc's shim"
#endif
#else
#include <vlibc/string.h>
#endif

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

int run_standard(void);

#define COUNT_OF(a) (sizeof(a) / sizeof((a)[0]))

// Ends the case with EXIT_FAILURE and says where.
#define CHECK(cond)                                                                  \
    do                                                                               \
    {                                                                                \
        if (!(cond))                                                                 \
        {                                                                            \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
            return EXIT_FAILURE;                                                     \
        }                                                                            \
    } while (0)

// The lengths every case runs: 0 to 64, then 5000.
enum
{
    length_count = 66,
    big_length = 5000
};

static size_t length_of(size_t k)
{
    return k < 65U ? k : (size_t)big_length;
}

// A byte of any value, and a byte of 1 to 255.
static unsigned char any_byte(size_t i, size_t seed)
{
    return (unsigned char)((i * 37U + seed) % 256U);
}

static unsigned char nonzero_byte(size_t i, size_t seed)
{
    return (unsigned char)(1U + (i * 37U + seed) % 255U);
}

// The platform's malloc, at the exact size (one byte for 0: C23 7.24.3 allows NULL there, the checks want a pointer).
static unsigned char* make(size_t n)
{
    return (unsigned char*)malloc(n != 0U ? n : 1U);
}

static int sign_of(int r)
{
    return (r > 0) - (r < 0);
}

// Pairs of bytes (x, y), x above y as unsigned char, across the sign boundary of char; the cases run each in both orders.
struct byte_pair
{
    unsigned char x;
    unsigned char y;
};

static const struct byte_pair all_pairs[] = {{0x80U, 0x7FU}, {0xFFU, 0x01U}, {0x80U, 0x00U}, {0x01U, 0x00U},
                                             {0xFFU, 0xFEU}, {0x7FU, 0x00U}, {0xFFU, 0x00U}};
static const struct byte_pair nonzero_pairs[] = {{0x80U, 0x7FU}, {0xFFU, 0x01U}, {0x7FU, 0x01U}, {0xFFU, 0xFEU},
                                                 {0x80U, 0x01U}};

// ---- strlen -------------------------------------------------------------------------------------------------------

static int run_vlibc_strlen(void)
{
    for (size_t k = 0U; k < length_count; ++k)
    {
        const size_t n = length_of(k);
        unsigned char* s = make(n + 1U);
        CHECK(s != NULL);
        int seen[256] = {0};
        for (size_t i = 0U; i < n; ++i)
        {
            s[i] = nonzero_byte(i, k);
            seen[s[i]] = 1;
        }
        s[n] = 0U;
        if (n == (size_t)big_length)
        {
            CHECK(seen[0] == 0);
            for (size_t v = 1U; v < 256U; ++v)
            {
                CHECK(seen[v] == 1);
            }
        }
        CHECK(vlibc_strlen((const char*)s) == n);
        CHECK(strlen((const char*)s) == n);
        if (n >= 2U)
        {
            const size_t cut = n / 2U;
            s[cut] = 0U;
            CHECK(vlibc_strlen((const char*)s) == cut);
            CHECK(strlen((const char*)s) == cut);
            s[cut] = nonzero_byte(cut, k);
            s[n - 1U] = 0U;
            CHECK(vlibc_strlen((const char*)s) == n - 1U);
        }
        free(s);
    }
    // Every byte value alone, then the terminator.
    for (unsigned v = 1U; v < 256U; ++v)
    {
        unsigned char* s = make(2U);
        CHECK(s != NULL);
        s[0] = (unsigned char)v;
        s[1] = 0U;
        CHECK(vlibc_strlen((const char*)s) == 1U);
        free(s);
    }
    CHECK(vlibc_strlen("") == 0U);
    CHECK(vlibc_strlen("abc") == 3U);
    return 0;
}

// ---- memcpy -------------------------------------------------------------------------------------------------------

static int run_vlibc_memcpy(void)
{
    enum
    {
        guard = 16
    };
    for (size_t k = 0U; k < length_count; ++k)
    {
        const size_t n = length_of(k);
        unsigned char* src = make(n);
        unsigned char* dst = make(n);
        unsigned char* ref = make(n);
        CHECK(src != NULL && dst != NULL && ref != NULL);
        for (size_t i = 0U; i < n; ++i)
        {
            src[i] = any_byte(i, k);
            dst[i] = 0x55U;
            ref[i] = 0x55U;
        }
        // The pattern has zero bytes: they do not stop the copy.
        void* r = vlibc_memcpy(dst, src, n);
        CHECK(r == (void*)dst);
        memcpy(ref, src, n);
        CHECK(memcmp(dst, ref, n) == 0);
        for (size_t i = 0U; i < n; ++i)
        {
            CHECK(dst[i] == any_byte(i, k));
        }

        // A larger destination: the bytes around the range stay as they were.
        unsigned char* big = make(n + 2U * guard);
        CHECK(big != NULL);
        for (size_t i = 0U; i < n + 2U * guard; ++i)
        {
            big[i] = 0xA5U;
        }
        r = vlibc_memcpy(big + guard, src, n);
        CHECK(r == (void*)(big + guard));
        for (size_t i = 0U; i < guard; ++i)
        {
            CHECK(big[i] == 0xA5U);
            CHECK(big[guard + n + i] == 0xA5U);
        }
        for (size_t i = 0U; i < n; ++i)
        {
            CHECK(big[guard + i] == any_byte(i, k));
        }
        free(big);
        free(ref);
        free(dst);
        free(src);
    }
    return 0;
}

// ---- memcmp -------------------------------------------------------------------------------------------------------

// vlibc_memcmp and the platform's agree with the expected sign.
static int memcmp_is(const unsigned char* a, const unsigned char* b, size_t n, int expected)
{
    const int r = vlibc_memcmp(a, b, n);
    const int p = memcmp(a, b, n);
    if (sign_of(r) != expected || sign_of(p) != expected)
    {
        fprintf(stderr, "memcmp: n = %zu, vlibc %d, platform %d, expected sign %d\n", n, r, p, expected);
        return 1;
    }
    return 0;
}

// a and b hold the same n bytes; make them differ at p, with x in a and y in b, and a difference the other way after it.
static int memcmp_at(unsigned char* a, unsigned char* b, size_t n, size_t p)
{
    const unsigned char keep = a[p];
    for (size_t j = 0U; j < 2U * COUNT_OF(all_pairs); ++j)
    {
        const struct byte_pair pair = all_pairs[j / 2U];
        const unsigned char x = (j % 2U == 0U) ? pair.x : pair.y;
        const unsigned char y = (j % 2U == 0U) ? pair.y : pair.x;
        const int expected = (x > y) - (x < y);
        a[p] = x;
        b[p] = y;
        if (memcmp_is(a, b, n, expected) != 0)
        {
            return 1;
        }
        if (p + 1U < n)
        {
            // The first difference decides, not the last.
            const unsigned char qa = a[n - 1U];
            const unsigned char qb = b[n - 1U];
            a[n - 1U] = expected > 0 ? 0x00U : 0xFFU;
            b[n - 1U] = expected > 0 ? 0xFFU : 0x00U;
            const int again = memcmp_is(a, b, n, expected);
            a[n - 1U] = qa;
            b[n - 1U] = qb;
            if (again != 0)
            {
                return 1;
            }
        }
    }
    a[p] = keep;
    b[p] = keep;
    return 0;
}

static int run_vlibc_memcmp(void)
{
    for (size_t k = 0U; k < length_count; ++k)
    {
        const size_t n = length_of(k);
        unsigned char* a = make(n);
        unsigned char* b = make(n);
        CHECK(a != NULL && b != NULL);
        for (size_t i = 0U; i < n; ++i)
        {
            a[i] = any_byte(i, k);
            b[i] = a[i];
        }
        CHECK(memcmp_is(a, b, n, 0) == 0);
        if (n > 0U)
        {
            const size_t step = n > 64U ? n / 2U : 1U;
            for (size_t p = 0U; p < n; p += step)
            {
                CHECK(memcmp_at(a, b, n, p) == 0);
            }
            CHECK(memcmp_at(a, b, n, n - 1U) == 0);
        }
        // Zero length: equal whatever the bytes are.
        CHECK(vlibc_memcmp(a, b, 0U) == 0);
        free(b);
        free(a);

        // A difference just after the range is not read.
        a = make(n + 1U);
        b = make(n + 1U);
        CHECK(a != NULL && b != NULL);
        for (size_t i = 0U; i < n; ++i)
        {
            a[i] = any_byte(i, k);
            b[i] = a[i];
        }
        a[n] = 0x00U;
        b[n] = 0xFFU;
        CHECK(vlibc_memcmp(a, b, n) == 0);
        free(b);
        free(a);
    }
    return 0;
}

// ---- strcmp -------------------------------------------------------------------------------------------------------

static int strcmp_is(const unsigned char* a, const unsigned char* b, int expected)
{
    const int r = vlibc_strcmp((const char*)a, (const char*)b);
    const int p = strcmp((const char*)a, (const char*)b);
    if (sign_of(r) != expected || sign_of(p) != expected)
    {
        fprintf(stderr, "strcmp: vlibc %d, platform %d, expected sign %d\n", r, p, expected);
        return 1;
    }
    return 0;
}

// a and b are the same string of length n; make them differ at p (x in a, y in b), and the other way after it.
static int strcmp_at(unsigned char* a, unsigned char* b, size_t n, size_t p)
{
    const unsigned char keep = a[p];
    for (size_t j = 0U; j < 2U * COUNT_OF(nonzero_pairs); ++j)
    {
        const struct byte_pair pair = nonzero_pairs[j / 2U];
        const unsigned char x = (j % 2U == 0U) ? pair.x : pair.y;
        const unsigned char y = (j % 2U == 0U) ? pair.y : pair.x;
        const int expected = (x > y) - (x < y);
        a[p] = x;
        b[p] = y;
        if (strcmp_is(a, b, expected) != 0)
        {
            return 1;
        }
        if (p + 1U < n)
        {
            const unsigned char qa = a[n - 1U];
            const unsigned char qb = b[n - 1U];
            a[n - 1U] = expected > 0 ? 0x01U : 0xFFU;
            b[n - 1U] = expected > 0 ? 0xFFU : 0x01U;
            const int again = strcmp_is(a, b, expected);
            a[n - 1U] = qa;
            b[n - 1U] = qb;
            if (again != 0)
            {
                return 1;
            }
        }
    }
    a[p] = keep;
    b[p] = keep;
    return 0;
}

static int run_vlibc_strcmp(void)
{
    for (size_t k = 0U; k < length_count; ++k)
    {
        const size_t n = length_of(k);
        unsigned char* a = make(n + 1U);
        unsigned char* b = make(n + 1U);
        CHECK(a != NULL && b != NULL);
        for (size_t i = 0U; i < n; ++i)
        {
            a[i] = nonzero_byte(i, k);
            b[i] = a[i];
        }
        a[n] = 0U;
        b[n] = 0U;
        CHECK(strcmp_is(a, b, 0) == 0);
        if (n > 0U)
        {
            const size_t step = n > 64U ? n / 2U : 1U;
            for (size_t p = 0U; p < n; p += step)
            {
                CHECK(strcmp_at(a, b, n, p) == 0);
            }
            CHECK(strcmp_at(a, b, n, n - 1U) == 0);
        }
        free(b);
        free(a);

        // A prefix is less than the longer string, for an extra byte below and above the sign boundary of char.
        for (size_t e = 0U; e < 2U; ++e)
        {
            a = make(n + 1U);
            b = make(n + 2U);
            CHECK(a != NULL && b != NULL);
            for (size_t i = 0U; i < n; ++i)
            {
                a[i] = nonzero_byte(i, k);
                b[i] = a[i];
            }
            a[n] = 0U;
            b[n] = e == 0U ? 0x41U : 0x80U;
            b[n + 1U] = 0U;
            CHECK(strcmp_is(a, b, -1) == 0);
            CHECK(strcmp_is(b, a, 1) == 0);
            free(b);
            free(a);
        }
    }
    CHECK(vlibc_strcmp("", "") == 0);
    CHECK(vlibc_strcmp("abc", "abc") == 0);
    CHECK(vlibc_strcmp("abc", "abcd") < 0);
    CHECK(vlibc_strcmp("abcd", "abc") > 0);
    CHECK(vlibc_strcmp("", "a") < 0);
    CHECK(vlibc_strcmp("a", "") > 0);
    CHECK(vlibc_strcmp("abc", "abd") < 0);
    CHECK(vlibc_strcmp("\x80", "\x7F") > 0);
    CHECK(vlibc_strcmp("\x7F", "\x80") < 0);
    CHECK(vlibc_strcmp("\xFF", "\x01") > 0);
    return 0;
}

// ---- strcpy -------------------------------------------------------------------------------------------------------

static int run_vlibc_strcpy(void)
{
    enum
    {
        guard = 16
    };
    for (size_t k = 0U; k < length_count; ++k)
    {
        const size_t n = length_of(k);
        // Both exact fit: a byte read past the source's terminator or written past the destination's is caught.
        unsigned char* src = make(n + 1U);
        unsigned char* dst = make(n + 1U);
        unsigned char* ref = make(n + 1U);
        CHECK(src != NULL && dst != NULL && ref != NULL);
        for (size_t i = 0U; i < n; ++i)
        {
            src[i] = nonzero_byte(i, k);
        }
        src[n] = 0U;
        for (size_t i = 0U; i <= n; ++i)
        {
            dst[i] = 0x55U;
            ref[i] = 0x55U;
        }
        char* r = vlibc_strcpy((char*)dst, (const char*)src);
        CHECK(r == (char*)dst);
        CHECK(memcmp(dst, src, n + 1U) == 0);
        CHECK(dst[n] == 0U);
        CHECK(strlen((const char*)dst) == n);
        // the platform's strcpy on the same input writes the same bytes
        CHECK(strcpy((char*)ref, (const char*)src) == (char*)ref);
        CHECK(memcmp(dst, ref, n + 1U) == 0);
        free(ref);

        unsigned char* big = make(n + 1U + 2U * guard);
        CHECK(big != NULL);
        for (size_t i = 0U; i < n + 1U + 2U * guard; ++i)
        {
            big[i] = 0xA5U;
        }
        r = vlibc_strcpy((char*)big + guard, (const char*)src);
        CHECK(r == (char*)big + guard);
        for (size_t i = 0U; i < guard; ++i)
        {
            CHECK(big[i] == 0xA5U);
            CHECK(big[guard + n + 1U + i] == 0xA5U);
        }
        CHECK(memcmp(big + guard, src, n + 1U) == 0);
        free(big);
        free(dst);
        free(src);
    }
    return 0;
}

// ---- memset -------------------------------------------------------------------------------------------------------

static int run_vlibc_memset(void)
{
    enum
    {
        guard = 16
    };
    const int values[] = {0, -1, 127, 128, 255, 256, 0x1FF, -128, -129, INT_MIN, INT_MAX};
    for (size_t v = 0U; v < COUNT_OF(values); ++v)
    {
        const int c = values[v];
        const unsigned char expected = (unsigned char)c;
        for (size_t k = 0U; k < length_count; ++k)
        {
            const size_t n = length_of(k);
            unsigned char* a = make(n);
            unsigned char* b = make(n);
            CHECK(a != NULL && b != NULL);
            for (size_t i = 0U; i < n; ++i)
            {
                a[i] = 0x33U;
                b[i] = 0x33U;
            }
            void* r = vlibc_memset(a, c, n);
            CHECK(r == (void*)a);
            memset(b, c, n);
            CHECK(memcmp(a, b, n) == 0);
            for (size_t i = 0U; i < n; ++i)
            {
                CHECK(a[i] == expected);
            }

            unsigned char* big = make(n + 2U * guard);
            CHECK(big != NULL);
            for (size_t i = 0U; i < n + 2U * guard; ++i)
            {
                big[i] = 0xA5U;
            }
            r = vlibc_memset(big + guard, c, n);
            CHECK(r == (void*)(big + guard));
            for (size_t i = 0U; i < guard; ++i)
            {
                CHECK(big[i] == 0xA5U);
                CHECK(big[guard + n + i] == 0xA5U);
            }
            for (size_t i = 0U; i < n; ++i)
            {
                CHECK(big[guard + i] == expected);
            }
            free(big);
            free(b);
            free(a);
        }
    }
    return 0;
}

int main(int argc, char** argv)
{
    if (argc != 2)
    {
        return EXIT_FAILURE;
    }
    const char* name = argv[1];
    if (strcmp(name, "vlibc_strlen") == 0)
    {
        return run_vlibc_strlen();
    }
    if (strcmp(name, "vlibc_memcpy") == 0)
    {
        return run_vlibc_memcpy();
    }
    if (strcmp(name, "vlibc_memcmp") == 0)
    {
        return run_vlibc_memcmp();
    }
    if (strcmp(name, "vlibc_strcmp") == 0)
    {
        return run_vlibc_strcmp();
    }
    if (strcmp(name, "vlibc_strcpy") == 0)
    {
        return run_vlibc_strcpy();
    }
    if (strcmp(name, "vlibc_memset") == 0)
    {
        return run_vlibc_memset();
    }
    if (strcmp(name, "standard") == 0)
    {
        return run_standard();
    }
    return EXIT_FAILURE;
}
