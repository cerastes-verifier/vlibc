// Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
// SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
//
// The cases of the <stdlib.h> tests, one function each; stdlib_test.cpp runs them under GoogleTest and checks how the
// ones that end the process end it.  Built as C and as C++, through <vlibc/stdlib.h> and (VLIBC_TEST_SHIM) through the
// shim directory.  The vlibc_ cases (cerastes decision 0048, M4.5d2v) check what <vlibc/stdlib.h> promises: results
// aligned for max_align_t (vlibc uses 16), a size of zero giving a unique block, NULL with errno ENOMEM or EINVAL, the
// frees leaving errno alone, and an abort on a free that can be seen to be wrong.

#ifdef VLIBC_TEST_SHIM
#include <stdlib.h>
#ifndef VLIBC_STDLIB_H
#error "<stdlib.h> did not reach vlibc's shim"
#endif
#else
#include <vlibc/stdlib.h>
#endif

#include <errno.h>
#include <signal.h>
#include <stdint.h>
#include <string.h>

#include "check.h"
#include "stdlib_run.h"

#define COUNT_OF(a) (sizeof(a) / sizeof((a)[0]))

// abort, exit and _Exit: stdlib_test.cpp checks how each ends the process.
void run_abort(void)
{
    abort();
}

void run_exit(void)
{
    exit(3);
}

void run_Exit(void)
{
    _Exit(4);
}

// malloc: an allocation written and read back (the result is cast: C++ has no implicit conversion from void*).
void run_malloc(void)
{
    int* p = (int*)malloc(sizeof(int));
    CHECK(p != NULL);
    *p = 42;
    CHECK_EQ_INT(*p, 42);
    free(p);
}

// calloc: an allocation whose every element is zero, then written and read back.
void run_calloc(void)
{
    enum
    {
        count = 4
    };
    int* p = (int*)calloc(count, sizeof(int));
    CHECK(p != NULL);
    for (int i = 0; i < count; ++i)
    {
        CHECK_EQ_INT(p[i], 0);
    }
    p[count - 1] = 7;
    CHECK_EQ_INT(p[count - 1], 7);
    free(p);
}

// free: free(NULL) does nothing (C23 7.24.3.3).
void run_free_null(void)
{
    free(NULL);
}

// ---- vlibc's allocator (decision 0048) -------------------------------------------------------------------------

// Byte i of a block written with `seed`: it differs from its neighbours, and from other seeds'.
static unsigned char pattern_byte(unsigned char seed, size_t i)
{
    return (unsigned char)(seed + i * 31U + (i >> 8U));
}

static void fill(unsigned char* p, size_t n, unsigned char seed)
{
    for (size_t i = 0; i < n; ++i)
    {
        p[i] = pattern_byte(seed, i);
    }
}

static int holds(const unsigned char* p, size_t n, unsigned char seed)
{
    for (size_t i = 0; i < n; ++i)
    {
        if (p[i] != pattern_byte(seed, i))
        {
            return 0;
        }
    }
    return 1;
}

static int is_zero(const unsigned char* p, size_t n)
{
    for (size_t i = 0; i < n; ++i)
    {
        if (p[i] != 0)
        {
            return 0;
        }
    }
    return 1;
}

static int aligned_for_max_align(const void* p)
{
    return (uintptr_t)p % 16U == 0;
}

// vlibc_malloc: boundary sizes (a 32 KiB slot holds 32752 bytes behind its 16-byte header, so 32752 and 32753 are
// the last small block and the first large one), all alive at once and patterned, so that an overlap shows; a size of
// zero gives a unique block; a request no system can serve is NULL with ENOMEM; the platform's allocator beside it.
void run_vlibc_malloc(void)
{
    static const size_t sizes[] = {0U, 1U, 15U, 16U, 17U, 32752U, 32753U, (size_t)1U << 20U, (size_t)16U << 20U};
    unsigned char* blocks[COUNT_OF(sizes)];
    for (size_t k = 0; k < COUNT_OF(sizes); ++k)
    {
        blocks[k] = (unsigned char*)vlibc_malloc(sizes[k]);
        CHECK(blocks[k] != NULL);
        CHECK(aligned_for_max_align(blocks[k]));
        fill(blocks[k], sizes[k], (unsigned char)(k + 1));
    }
    for (size_t k = 0; k < COUNT_OF(sizes); ++k)
    {
        CHECK(holds(blocks[k], sizes[k], (unsigned char)(k + 1)));
        for (size_t j = 0; j < k; ++j)
        {
            CHECK(blocks[j] != blocks[k]);
        }
    }
    for (size_t k = 0; k < COUNT_OF(sizes); ++k)
    {
        vlibc_free(blocks[k]);
    }

    void* a = vlibc_malloc(0);
    void* b = vlibc_malloc(0);
    CHECK(a != NULL && b != NULL && a != b);
    vlibc_free(a);
    vlibc_free(b);

    errno = 0;
    CHECK_EQ_PTR(vlibc_malloc(SIZE_MAX), NULL);
    CHECK_EQ_INT(errno, ENOMEM);
    errno = 0;
    CHECK_EQ_PTR(vlibc_malloc((size_t)PTRDIFF_MAX), NULL);
    CHECK_EQ_INT(errno, ENOMEM);

    // the platform's heap beside vlibc's: neither disturbs the other's blocks
    unsigned char* platform = (unsigned char*)malloc(100);
    unsigned char* ours = (unsigned char*)vlibc_malloc(100);
    CHECK(platform != NULL && ours != NULL && platform != ours);
    fill(platform, 100, 11);
    fill(ours, 100, 22);
    CHECK(holds(platform, 100, 11));
    CHECK(holds(ours, 100, 22));
    free(platform);
    CHECK(holds(ours, 100, 22));
    vlibc_free(ours);
}

// vlibc_calloc: zero blocks small and large, zero again in a slot that held other bytes, a zero product gives a unique
// block, an overflowing product is NULL with ENOMEM.
void run_vlibc_calloc(void)
{
    unsigned char* p = (unsigned char*)vlibc_calloc(16, 4);
    CHECK(p != NULL && aligned_for_max_align(p) && is_zero(p, 64));
    vlibc_free(p);
    p = (unsigned char*)vlibc_calloc(1000, 1000);
    CHECK(p != NULL && aligned_for_max_align(p) && is_zero(p, 1000U * 1000U));
    p[0] = 1;
    p[1000U * 1000U - 1] = 1;
    vlibc_free(p);

    // a slot freed with bytes in it and taken again by calloc is zero
    static const size_t reuse[] = {1U, 16U, 100U, 1000U, 10000U, 32752U};
    for (size_t k = 0; k < COUNT_OF(reuse); ++k)
    {
        unsigned char* dirty = (unsigned char*)vlibc_malloc(reuse[k]);
        CHECK(dirty != NULL);
        memset(dirty, 0xA5, reuse[k]);
        vlibc_free(dirty);
        unsigned char* clean = (unsigned char*)vlibc_calloc(1, reuse[k]);
        CHECK(clean != NULL && is_zero(clean, reuse[k]));
        vlibc_free(clean);
    }

    void* z1 = vlibc_calloc(0, 8);
    void* z2 = vlibc_calloc(8, 0);
    void* z3 = vlibc_calloc(0, 0);
    CHECK(z1 != NULL && z2 != NULL && z3 != NULL);
    CHECK(z1 != z2 && z1 != z3 && z2 != z3);
    vlibc_free(z1);
    vlibc_free(z2);
    vlibc_free(z3);

    errno = 0;
    CHECK_EQ_PTR(vlibc_calloc(SIZE_MAX, 2), NULL);
    CHECK_EQ_INT(errno, ENOMEM);
    errno = 0;
    CHECK_EQ_PTR(vlibc_calloc(SIZE_MAX / 2U + 1U, 2), NULL);
    CHECK_EQ_INT(errno, ENOMEM);
    errno = 0;
    CHECK_EQ_PTR(vlibc_calloc(2, SIZE_MAX / 2U + 1U), NULL);
    CHECK_EQ_INT(errno, ENOMEM);
    errno = 0;
    CHECK_EQ_PTR(vlibc_calloc((size_t)PTRDIFF_MAX, 1), NULL);
    CHECK_EQ_INT(errno, ENOMEM);
}

// vlibc_realloc: along a chain of sizes (small to small, small to large, large to larger, large to small) the old
// prefix survives; realloc(NULL, n) is malloc(n); realloc(p, 0) returns NULL with EINVAL and leaves p allocated and
// unchanged; a request no system can serve is NULL with ENOMEM and leaves p allocated and unchanged.
void run_vlibc_realloc(void)
{
    static const size_t chain[] = {10U,    20U,    100U,   1000U, 32752U, 32753U, 100000U, (size_t)1U << 21U,
                                   50000U, 40000U, 32000U, 5000U, 50U,    17U,    1U};
    unsigned char* p = (unsigned char*)vlibc_realloc(NULL, chain[0]);
    CHECK(p != NULL && aligned_for_max_align(p));
    fill(p, chain[0], 1);
    for (size_t k = 1; k < COUNT_OF(chain); ++k)
    {
        size_t had = chain[k - 1], want = chain[k];
        unsigned char* q = (unsigned char*)vlibc_realloc(p, want);
        CHECK(q != NULL && aligned_for_max_align(q));
        CHECK(holds(q, had < want ? had : want, (unsigned char)k));
        fill(q, want, (unsigned char)(k + 1));
        p = q;
    }
    vlibc_free(p);

    p = (unsigned char*)vlibc_realloc(NULL, 0);  // realloc(NULL, 0) is malloc(0): a unique block
    unsigned char* p2 = (unsigned char*)vlibc_realloc(NULL, 0);
    CHECK(p != NULL && p2 != NULL && p != p2);
    vlibc_free(p);
    vlibc_free(p2);

    static const size_t held[] = {100U, 100000U};  // a small and a large block
    for (size_t k = 0; k < COUNT_OF(held); ++k)
    {
        p = (unsigned char*)vlibc_malloc(held[k]);
        CHECK(p != NULL);
        fill(p, held[k], 7);
        errno = 0;
        CHECK_EQ_PTR(vlibc_realloc(p, 0), NULL);
        CHECK_EQ_INT(errno, EINVAL);
        CHECK(holds(p, held[k], 7));
        errno = 0;
        CHECK_EQ_PTR(vlibc_realloc(p, SIZE_MAX), NULL);
        CHECK_EQ_INT(errno, ENOMEM);
        CHECK(holds(p, held[k], 7));
        p[held[k] - 1] = 9;  // still ours to write
        vlibc_free(p);
    }
}

// vlibc_aligned_alloc: every power of two from 1 to 2^24 with sizes 0, 1, 1000 and 100000, freed alternately by
// vlibc_free and vlibc_free_aligned_sized; an alignment that is not a supported power of two is NULL with EINVAL.
void run_vlibc_aligned_alloc(void)
{
    static const size_t sizes[] = {0U, 1U, 1000U, 100000U};
    unsigned flip = 0;
    for (unsigned lg = 0; lg <= 24; ++lg)
    {
        size_t alignment = (size_t)1U << lg;
        for (size_t k = 0; k < COUNT_OF(sizes); ++k)
        {
            size_t n = sizes[k];
            unsigned char* p = (unsigned char*)vlibc_aligned_alloc(alignment, n);
            CHECK(p != NULL);
            CHECK_EQ_SIZE((uintptr_t)p % alignment, 0);
            CHECK(aligned_for_max_align(p));
            fill(p, n, (unsigned char)(lg + k));
            CHECK(holds(p, n, (unsigned char)(lg + k)));
            if (flip++ % 2U == 0)
            {
                vlibc_free(p);
            }
            else
            {
                vlibc_free_aligned_sized(p, alignment, n);
            }
        }
    }
    static const size_t bad[] = {0U, 3U, 24U, 48U, (size_t)1U << 31U, SIZE_MAX};
    for (size_t k = 0; k < COUNT_OF(bad); ++k)
    {
        errno = 0;
        CHECK_EQ_PTR(vlibc_aligned_alloc(bad[k], 64), NULL);
        CHECK_EQ_INT(errno, EINVAL);
    }
}

// vlibc_free: free(NULL) does nothing, and no free changes errno (a small block, a large one, an aligned one).
void run_vlibc_free(void)
{
    vlibc_free(NULL);
    errno = EDOM;
    vlibc_free(NULL);
    CHECK_EQ_INT(errno, EDOM);

    void* small = vlibc_malloc(100);
    CHECK(small != NULL);
    errno = EDOM;
    vlibc_free(small);
    CHECK_EQ_INT(errno, EDOM);

    void* large = vlibc_malloc((size_t)1U << 20U);
    CHECK(large != NULL);
    errno = EDOM;
    vlibc_free(large);
    CHECK_EQ_INT(errno, EDOM);

    void* aligned = vlibc_aligned_alloc(256, 10);
    CHECK(aligned != NULL);
    errno = EDOM;
    vlibc_free(aligned);
    CHECK_EQ_INT(errno, EDOM);

    // a freed slot is taken again, intact
    void* first = vlibc_malloc(40);
    vlibc_free(first);
    unsigned char* again = (unsigned char*)vlibc_malloc(40);
    CHECK(again != NULL);
    fill(again, 40, 5);
    CHECK(holds(again, 40, 5));
    vlibc_free(again);
}

// vlibc_free_sized: after malloc, calloc (the product) and realloc (its last size); NULL; errno unchanged.
void run_vlibc_free_sized(void)
{
    vlibc_free_sized(NULL, 0);
    vlibc_free_sized(NULL, 123);

    void* p = vlibc_malloc(100);
    CHECK(p != NULL);
    errno = EDOM;
    vlibc_free_sized(p, 100);
    CHECK_EQ_INT(errno, EDOM);

    p = vlibc_calloc(10, 10);
    CHECK(p != NULL);
    errno = EDOM;
    vlibc_free_sized(p, 100);
    CHECK_EQ_INT(errno, EDOM);

    p = vlibc_malloc(10);
    CHECK(p != NULL);
    p = vlibc_realloc(p, 5000);
    CHECK(p != NULL);
    errno = EDOM;
    vlibc_free_sized(p, 5000);
    CHECK_EQ_INT(errno, EDOM);

    p = vlibc_malloc((size_t)1U << 20U);
    CHECK(p != NULL);
    errno = EDOM;
    vlibc_free_sized(p, (size_t)1U << 20U);
    CHECK_EQ_INT(errno, EDOM);

    p = vlibc_malloc(0);
    CHECK(p != NULL);
    vlibc_free_sized(p, 0);
}

// vlibc_free_aligned_sized: after aligned_alloc; NULL; errno unchanged.
void run_vlibc_free_aligned_sized(void)
{
    vlibc_free_aligned_sized(NULL, 64, 0);
    vlibc_free_aligned_sized(NULL, 3, 123);

    void* p = vlibc_aligned_alloc(64, 1000);
    CHECK(p != NULL);
    errno = EDOM;
    vlibc_free_aligned_sized(p, 64, 1000);
    CHECK_EQ_INT(errno, EDOM);

    p = vlibc_aligned_alloc(4096, (size_t)1U << 20U);
    CHECK(p != NULL);
    errno = EDOM;
    vlibc_free_aligned_sized(p, 4096, (size_t)1U << 20U);
    CHECK_EQ_INT(errno, EDOM);

    p = vlibc_aligned_alloc(1, 0);
    CHECK(p != NULL);
    vlibc_free_aligned_sized(p, 1, 0);
}

// The misuse the allocator can see ends the program with SIGABRT (<vlibc/stdlib.h>); stdlib_test.cpp expects it.
void run_vlibc_free_twice(void)
{
    void* p = vlibc_malloc(100);
    CHECK(p != NULL);
    vlibc_free(p);
    vlibc_free(p);
}

void run_vlibc_free_sized_wrong(void)
{
    void* p = vlibc_malloc(100);
    CHECK(p != NULL);
    vlibc_free_sized(p, 99);
}

void run_vlibc_free_aligned_sized_wrong(void)
{
    void* p = vlibc_aligned_alloc(64, 100);
    CHECK(p != NULL);
    vlibc_free_aligned_sized(p, 32, 100);  // the alignment is not the block's
}

void run_vlibc_free_aligned_sized_wrong_size(void)
{
    void* p = vlibc_aligned_alloc(64, 100);
    CHECK(p != NULL);
    vlibc_free_aligned_sized(p, 64, 101);  // the size is not the block's
}

void run_vlibc_free_sized_aligned(void)
{
    void* p = vlibc_aligned_alloc(64, 100);
    CHECK(p != NULL);
    vlibc_free_sized(p, 100);  // an aligned_alloc block passed to the unaligned form
}

// The lock is released before the allocator aborts (alloc_core.c's misuse): a SIGABRT handler that allocates must not
// deadlock.  The handler takes vlibc_malloc's lock and ends the program with status 7; a held lock would hang the run
// (ctest's timeout fails it).
static void abort_handler(int signal_number)
{
    (void)signal_number;
    void* q = vlibc_malloc(8);
    _Exit(q != NULL ? 7 : 8);
}

void run_vlibc_abort_handler(void)
{
    signal(SIGABRT, abort_handler);
    void* p = vlibc_malloc(100);
    CHECK(p != NULL);
    vlibc_free(p);
    vlibc_free(p);  // the misuse: abort(), whose handler allocates
}
