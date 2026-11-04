// Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
// SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
//
// The allocator under load (cerastes decision 0048, milestone M4.5d2v).  Built as C and as C++ through
// <vlibc/stdlib.h> and linked with libvlibc and the platform's threads; test/CMakeLists.txt runs each case and expects
// exit status 0.  A failure ends the process at once with a message that names the line, the seed, the thread and the
// operation, so a run can be repeated.
//
//   stress   one thread, 200000 operations over 4096 shadow slots: vlibc_malloc, vlibc_calloc and vlibc_aligned_alloc
//            into empty slots; vlibc_free, vlibc_free_sized, vlibc_free_aligned_sized and vlibc_realloc on live ones.
//            Every block carries a pattern that is checked when it is freed and when it is moved by a realloc, so a
//            block that overlaps another, a lost write, a bad realloc prefix or a calloc block that is not zero all
//            show.  The sizes are skewed (mostly tiny, a few around the 32 KiB class limit and above it) and the run
//            ends by freeing every block.
//   threads  8 threads of 30000 operations each, on slots of their own.  One operation in eight goes through a
//            mutex-protected mailbox of 64 entries: a thread hands a live block over, or takes one that another thread
//            left and frees it, so blocks are freed by a thread other than the one that made them.  The main thread
//            frees what the mailbox still holds at the end.  Under ThreadSanitizer (scripts/check.sh's tsan configs)
//            this checks the allocator's lock.
//
// The seed is fixed: the run is the same every time, and a failure is repeatable.

#include <vlibc/stdlib.h>

#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define COUNT_OF(a) (sizeof(a) / sizeof((a)[0]))

#define SEED UINT64_C(0x5EED5EED0D15EA5E)

enum
{
    STRESS_SLOTS = 4096,
    STRESS_OPS = 200000,
    THREADS = 8,
    THREAD_SLOTS = 256,
    THREAD_OPS = 30000,
    MAILBOX = 64,
};

struct slot
{
    unsigned char* p;
    size_t size;
    // 0: from vlibc_malloc, vlibc_calloc or vlibc_realloc; else the alignment asked of vlibc_aligned_alloc
    size_t align;
    unsigned char seed;
    int live;
};

struct world
{
    uint64_t rng;
    unsigned id;  // the thread's number, 0 for `stress`
    unsigned long op;
    int big;  // sizes above 66000 allowed
};

[[noreturn]] static void die(int line, const char* what, const struct world* w)
{
    fprintf(stderr, "stdlib_stress.c:%d: check failed: %s (seed 0x%llx, thread %u, operation %lu)\n", line, what,
            (unsigned long long)SEED, w->id, w->op);
    fflush(stderr);
    _Exit(EXIT_FAILURE);
}

#define CHECK(w, cond)                 \
    do                                 \
    {                                  \
        if (!(cond))                   \
        {                              \
            die(__LINE__, #cond, (w)); \
        }                              \
    } while (0)

// splitmix64.
static uint64_t next(struct world* w)
{
    uint64_t z = (w->rng += UINT64_C(0x9E3779B97F4A7C15));
    z = (z ^ (z >> 30U)) * UINT64_C(0xBF58476D1CE4E5B9);
    z = (z ^ (z >> 27U)) * UINT64_C(0x94D049BB133111EB);
    return z ^ (z >> 31U);
}

// Skewed: 70% up to 64 bytes, 24% up to 1 KiB, 3.5% up to 32000, 1% around the 32752-byte limit of the largest small
// block, 1.2% up to 66000, and a few larger (up to 196000 when w->big, else around 40000).
static size_t pick_size(struct world* w)
{
    uint64_t r = next(w) % 1000U;
    uint64_t x = next(w);
    if (r < 700)
    {
        return (size_t)(x % 65U);
    }
    if (r < 940)
    {
        return (size_t)(65U + x % 960U);
    }
    if (r < 975)
    {
        return (size_t)(1025U + x % 31000U);
    }
    if (r < 985)
    {
        return (size_t)(32740U + x % 30U);
    }
    if (r < 997)
    {
        return (size_t)(32771U + x % 33230U);
    }
    return w->big ? (size_t)(66001U + x % 130000U) : (size_t)(40000U + x % 20000U);
}

static unsigned char pattern_byte(unsigned char seed, size_t i)
{
    return (unsigned char)(seed + i * 31U + (i >> 8U));
}

// The bytes of a block that are written and checked: all of them up to 1024, else the first 256, 128 around the
// middle and the last 256 (a larger block is mostly bytes nobody looks at, and under ThreadSanitizer every byte costs).
static size_t sampled(size_t n, size_t lo[3], size_t hi[3])
{
    if (n <= 1024)
    {
        lo[0] = 0;
        hi[0] = n;
        return 1;
    }
    lo[0] = 0;
    hi[0] = 256;
    lo[1] = n / 2 - 64;
    hi[1] = n / 2 + 64;
    lo[2] = n - 256;
    hi[2] = n;
    return 3;
}

static void fill(unsigned char* p, size_t n, unsigned char seed)
{
    size_t lo[3], hi[3];
    size_t k = sampled(n, lo, hi);
    for (size_t j = 0; j < k; ++j)
    {
        for (size_t i = lo[j]; i < hi[j]; ++i)
        {
            p[i] = pattern_byte(seed, i);
        }
    }
}

// The first `limit` bytes of a block of `n` bytes written by fill(.., n, seed): the sampled bytes below `limit`.
static int holds(const unsigned char* p, size_t n, size_t limit, unsigned char seed)
{
    size_t lo[3], hi[3];
    size_t k = sampled(n, lo, hi);
    for (size_t j = 0; j < k; ++j)
    {
        size_t end = hi[j] < limit ? hi[j] : limit;
        for (size_t i = lo[j]; i < end; ++i)
        {
            if (p[i] != pattern_byte(seed, i))
            {
                return 0;
            }
        }
    }
    return 1;
}

// A block from vlibc_calloc is zero: all of it up to 32 KiB (a slot that held bytes before), else the sampled bytes (a
// fresh mapping is zero, and the rest is untouched).
static int is_zero(const unsigned char* p, size_t n)
{
    size_t lo[3], hi[3];
    size_t k;
    if (n <= 32768)
    {
        lo[0] = 0;
        hi[0] = n;
        k = 1;
    }
    else
    {
        k = sampled(n, lo, hi);
    }
    for (size_t j = 0; j < k; ++j)
    {
        for (size_t i = lo[j]; i < hi[j]; ++i)
        {
            if (p[i] != 0)
            {
                return 0;
            }
        }
    }
    return 1;
}

// A block into `s`: from vlibc_malloc, vlibc_calloc (the product split in 1, 2, 4 or 8 elements) or vlibc_aligned_alloc
// (an alignment of 1 to 4096).
static void op_alloc(struct world* w, struct slot* s)
{
    size_t n = pick_size(w);
    unsigned char* p = NULL;
    s->align = 0;
    switch (next(w) % 3U)
    {
        case 0:
            p = (unsigned char*)vlibc_malloc(n);
            break;
        case 1:
        {
            size_t parts = (size_t)1U << (next(w) % 4U);
            size_t each = n / parts;
            n = parts * each;
            p = (unsigned char*)vlibc_calloc(parts, each);
            CHECK(w, p != NULL);
            CHECK(w, is_zero(p, n));
            break;
        }
        default:
        {
            size_t alignment = (size_t)1U << (next(w) % 13U);
            p = (unsigned char*)vlibc_aligned_alloc(alignment, n);
            CHECK(w, p != NULL);
            CHECK(w, (uintptr_t)p % alignment == 0);
            s->align = alignment;
            break;
        }
    }
    CHECK(w, p != NULL);
    CHECK(w, (uintptr_t)p % 16U == 0);
    s->p = p;
    s->size = n;
    s->seed = (unsigned char)next(w);
    s->live = 1;
    fill(p, n, s->seed);
}

// Checks the block's pattern and frees it by one of the forms that fit how it was made.
static void op_free(struct world* w, struct slot* s)
{
    CHECK(w, s->live);
    CHECK(w, holds(s->p, s->size, s->size, s->seed));
    if (s->align != 0)
    {
        if (next(w) % 2U == 0)
        {
            vlibc_free(s->p);
        }
        else
        {
            vlibc_free_aligned_sized(s->p, s->align, s->size);
        }
    }
    else
    {
        if (next(w) % 2U == 0)
        {
            vlibc_free(s->p);
        }
        else
        {
            vlibc_free_sized(s->p, s->size);
        }
    }
    s->p = NULL;
    s->live = 0;
}

// vlibc_realloc of a block made without an alignment: the old prefix must survive the move, and a size of zero must
// leave the block alone (NULL, EINVAL).
static void op_realloc(struct world* w, struct slot* s)
{
    CHECK(w, s->live && s->align == 0);
    size_t n = pick_size(w);
    if (n == 0)
    {
        if (next(w) % 2U == 0)
        {
            errno = 0;
            CHECK(w, vlibc_realloc(s->p, 0) == NULL);
            CHECK(w, errno == EINVAL);
            CHECK(w, holds(s->p, s->size, s->size, s->seed));
            return;
        }
        n = 1;
    }
    unsigned char* q = (unsigned char*)vlibc_realloc(s->p, n);
    CHECK(w, q != NULL);
    CHECK(w, (uintptr_t)q % 16U == 0);
    size_t keep = s->size < n ? s->size : n;
    CHECK(w, holds(q, s->size, keep, s->seed));
    s->p = q;
    s->size = n;
    s->seed = (unsigned char)next(w);
    fill(q, n, s->seed);
}

// One operation on a random slot of `slots`: an empty slot is allocated, a live one is freed (60%) or moved by realloc.
static void step(struct world* w, struct slot* slots, size_t count)
{
    struct slot* s = &slots[next(w) % count];
    if (!s->live)
    {
        op_alloc(w, s);
    }
    else if (next(w) % 10U < 6U || s->align != 0)
    {
        op_free(w, s);
    }
    else
    {
        op_realloc(w, s);
    }
}

static struct slot stress_slots[STRESS_SLOTS];

static int run_stress(void)
{
    struct world w;
    w.rng = SEED;
    w.id = 0;
    w.op = 0;
    w.big = 1;
    for (; w.op < STRESS_OPS; ++w.op)
    {
        step(&w, stress_slots, STRESS_SLOTS);
    }
    for (size_t i = 0; i < STRESS_SLOTS; ++i)
    {
        if (stress_slots[i].live)
        {
            op_free(&w, &stress_slots[i]);
        }
    }
    return 0;
}

// ---- threads ----------------------------------------------------------------------------------------------------

struct mail
{
    struct slot block;  // block.live: the entry is full
};

static struct mail mailbox[MAILBOX];
static pthread_mutex_t mailbox_lock = PTHREAD_MUTEX_INITIALIZER;
static struct slot thread_slots[THREADS][THREAD_SLOTS];

static void lock_mailbox(struct world* w)
{
    CHECK(w, pthread_mutex_lock(&mailbox_lock) == 0);
}

static void unlock_mailbox(struct world* w)
{
    CHECK(w, pthread_mutex_unlock(&mailbox_lock) == 0);
}

// Hands the live block of `s` over (if the mailbox has room) or takes a block that another thread left, and frees it.
static void mail(struct world* w, struct slot* s)
{
    size_t start = (size_t)(next(w) % MAILBOX);
    if (s->live && next(w) % 2U == 0)
    {
        lock_mailbox(w);
        for (size_t k = 0; k < MAILBOX; ++k)
        {
            struct mail* m = &mailbox[(start + k) % MAILBOX];
            if (!m->block.live)
            {
                m->block = *s;
                s->p = NULL;
                s->live = 0;
                break;
            }
        }
        unlock_mailbox(w);
        return;
    }
    struct slot taken;
    memset(&taken, 0, sizeof taken);
    lock_mailbox(w);
    for (size_t k = 0; k < MAILBOX; ++k)
    {
        struct mail* m = &mailbox[(start + k) % MAILBOX];
        if (m->block.live)
        {
            taken = m->block;
            m->block.live = 0;
            m->block.p = NULL;
            break;
        }
    }
    unlock_mailbox(w);
    if (taken.live)
    {
        op_free(w, &taken);
    }
}

static void* worker(void* arg)
{
    unsigned id = (unsigned)(uintptr_t)arg;
    struct world w;
    w.rng = SEED ^ ((uint64_t)(id + 1) * UINT64_C(0xD6E8FEB86659FD93));
    w.id = id + 1;
    w.op = 0;
    w.big = 0;
    struct slot* slots = thread_slots[id];
    for (; w.op < THREAD_OPS; ++w.op)
    {
        if (next(&w) % 8U == 0)
        {
            mail(&w, &slots[next(&w) % THREAD_SLOTS]);
        }
        else
        {
            step(&w, slots, THREAD_SLOTS);
        }
    }
    for (size_t i = 0; i < THREAD_SLOTS; ++i)
    {
        if (slots[i].live)
        {
            op_free(&w, &slots[i]);
        }
    }
    return NULL;
}

static int run_threads(void)
{
    struct world w;
    w.rng = SEED;
    w.id = 0;
    w.op = 0;
    w.big = 0;
    pthread_t threads[THREADS];
    for (unsigned i = 0; i < THREADS; ++i)
    {
        CHECK(&w, pthread_create(&threads[i], NULL, worker, (void*)(uintptr_t)i) == 0);
    }
    for (unsigned i = 0; i < THREADS; ++i)
    {
        CHECK(&w, pthread_join(threads[i], NULL) == 0);
    }
    for (size_t k = 0; k < MAILBOX; ++k)
    {
        if (mailbox[k].block.live)
        {
            op_free(&w, &mailbox[k].block);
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
    if (strcmp(argv[1], "stress") == 0)
    {
        return run_stress();
    }
    if (strcmp(argv[1], "threads") == 0)
    {
        return run_threads();
    }
    return EXIT_FAILURE;
}
