// Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
// SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
//
// vlibc's allocator (cerastes decision 0048, milestone M4.5d2v): vlibc_malloc, vlibc_calloc, vlibc_realloc,
// vlibc_free, vlibc_aligned_alloc, vlibc_free_sized and vlibc_free_aligned_sized (C23 7.24.3), complete and usable
// without cerastes.  <vlibc/stdlib.h> says what each does where C23 leaves a choice.  Nothing here defines, aliases
// or interposes a standard name.
//
// This file is portable C23 for cerastes to verify once it can read arrays, pointer arithmetic and char storage
// (after M4.6).  So it is kept plain: no lock, no atomics, no POSIX (the glue, alloc_glue.h, has them), every pointer
// it makes comes from `unsigned char*` arithmetic and never from an integer, and the invariants are comments.
// Every public function takes the glue's one lock around its work, which is what puts the calls in a total order
// (7.24.3p2); everything below the public functions runs with the lock held.
//
// Layout.  A block is a result pointer r, a 16-byte header at r - 16, and `size` bytes at r.  The storage it lives in
// starts at S, a multiple of 16 below the header (offset = (r - 16) - S, so S = header - offset).
//   small: S is a slot of one of CLASSES power-of-two sizes (32 B ... 32 KiB), cut by bump from 1 MiB regions that the
//          glue maps and nothing unmaps; a freed slot goes on its class's LIFO free list.
//   large: S is its own mapping (page-aligned), which starts with a 16-byte large_hdr holding the mapping's length and
//          is unmapped when the block is freed.  A fresh mapping is all zero, which vlibc_calloc relies on.
// Invariants (the lock held):
//   I1 every block ever returned and not yet freed has state LIVE; its header is at r - 16, 16-aligned;
//   I2 r is a multiple of a_eff = max(alignment, 16); r - S <= a_eff for a small block, so `size + a_eff` bytes at S
//      hold it, and r - S <= a_eff + 16 for a large one (its large_hdr comes first), so `size + a_eff + 16` bytes do;
//   I3 a small block's capacity (slot size - offset - 16) is at least `size`, a large block's (length - offset - 16)
//      too; `size` is the size last requested;
//   I4 a slot on free_list[c] is a free slot of class c; its first word links to the next; its header (at S + offset)
//      has state FREED, so a second free of the same pointer is seen until the slot is reused;
//   I5 bump..bump_end is unused memory of the current region, bump a multiple of 32.

#include <vlibc/stdlib.h>

#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "alloc_glue.h"

// Every result is at least 16-aligned (max_align_t is 8 on arm64 macOS and 16 on x86-64; 16 serves both).
static_assert(alignof(max_align_t) <= 16, "the allocator's results are 16-aligned");

enum
{
    HEADER = 16,   // sizeof(struct header)
    CLASSES = 11,  // slot sizes 32 << 0 ... 32 << 10 = 32 KiB
    MIN_SLOT = 32,
    CLS_LARGE = 255,
    ALIGN_MAX_LOG2 = 30,  // vlibc_aligned_alloc takes every power of two up to 2^30
    LIVE = 0xA11C,
    FREED = 0xF4EE,
};

#define REGION ((size_t)1U << 20U)  // a small-slot region
#define MAX_SLOT ((size_t)MIN_SLOT << (CLASSES - 1))
#define MAX_REQUEST ((size_t)PTRDIFF_MAX / 2U)  // above this: NULL, so no sum below overflows

struct header
{
    size_t size;      // the size last requested
    uint32_t offset;  // from the storage start S to this header
    uint8_t cls;      // 0 ... CLASSES - 1, or CLS_LARGE
    uint8_t align;    // 0 from malloc, calloc and realloc; 1 + log2(a) from aligned_alloc(a, ...)
    uint16_t state;   // LIVE or FREED
};

static_assert(sizeof(struct header) == HEADER, "the header is 16 bytes");

struct large_hdr
{
    size_t length;  // of the whole mapping
    size_t unused;
};

static_assert(sizeof(struct large_hdr) == HEADER, "the large header is 16 bytes");

static unsigned char* free_list[CLASSES];  // I4
static unsigned char* bump;                // I5
static unsigned char* bump_end;

static struct header* header_of(void* p)
{
    return (struct header*)((unsigned char*)p - HEADER);
}

static unsigned char* storage_of(struct header* h)
{
    return (unsigned char*)h - h->offset;
}

// Ends the program on misuse (a pointer that is not a live block, or a size or alignment that is not the block's).
// The lock is released first, so that an abort handler that allocates does not deadlock.  Not an assert: NDEBUG
// changes nothing.
[[noreturn]] static void misuse(void)
{
    vlibc_glue_unlock();
    abort();
}

// need <= MAX_SLOT
static unsigned class_for(size_t need)
{
    unsigned c = 0U;

    while (((size_t)MIN_SLOT << c) < need)
    {
        ++c;
    }

    return c;
}

static size_t capacity_of(struct header* h)
{
    if (h->cls == CLS_LARGE)
    {
        return ((struct large_hdr*)storage_of(h))->length - h->offset - HEADER;
    }

    return ((size_t)MIN_SLOT << h->cls) - h->offset - HEADER;
}

// A slot of `slot` bytes (a multiple of 32), or NULL.
static unsigned char* carve(size_t slot)
{
    // No region yet: bump and bump_end are both NULL, and two null pointers are not subtracted (C23 6.5.7p10).
    if (bump == NULL || (size_t)(bump_end - bump) < slot)
    {
        // The rest of the old region (less than a slot) is left unused.
        // The glue maps whole pages: a region must be pages.
        if (REGION % vlibc_glue_page_size() != 0U)
        {
            misuse();
        }

        unsigned char* region = vlibc_glue_map(REGION);

        if (region == NULL)
        {
            return NULL;
        }

        bump = region;
        bump_end = region + REGION;
    }

    unsigned char* s = bump;
    bump += slot;

    return s;
}

// A new block of `size` bytes aligned to a_eff (a power of two >= 16), or NULL.  `align` is the header's code.
static unsigned char* allocate(size_t size, size_t a_eff, unsigned align)
{
    if (size > MAX_REQUEST)
    {
        return NULL;
    }

    size_t need = size + a_eff;  // I2: room for the header, the padding to r and the block
    unsigned char* s;
    unsigned cls;

    if (need <= MAX_SLOT)
    {
        cls = class_for(need);

        if (free_list[cls] != NULL)
        {
            s = free_list[cls];
            unsigned char* next;
            memcpy(&next, s, sizeof next);
            free_list[cls] = next;
        }
        else
        {
            s = carve((size_t)MIN_SLOT << cls);

            if (s == NULL)
            {
                return NULL;
            }
        }
    }
    else
    {
        // The mapping also holds a large_hdr before the block header, so the block starts at least 32 bytes in.
        size_t page = vlibc_glue_page_size();
        size_t length = (size + a_eff + HEADER + page - 1U) / page * page;
        s = vlibc_glue_map(length);

        if (s == NULL)
        {
            return NULL;
        }

        ((struct large_hdr*)s)->length = length;
        cls = CLS_LARGE;
    }

    // r is the first multiple of a_eff at or after the first place the header could end (S + 16, or S + 32 if large).
    // It is found from S's address as a number, and made by moving S forward.
    size_t first = cls == CLS_LARGE ? 2U * HEADER : HEADER;
    size_t pad = (a_eff - (uintptr_t)(s + first) % a_eff) % a_eff;
    unsigned char* r = s + first + pad;
    struct header* h = header_of(r);
    h->size = size;
    h->offset = (uint32_t)(first - HEADER + pad);
    h->cls = (uint8_t)cls;
    h->align = (uint8_t)align;
    h->state = LIVE;

    return r;
}

// Ends the block h (LIVE): small slots go on their free list, large mappings go back to the system.
static void release(struct header* h)
{
    unsigned char* s = storage_of(h);
    h->state = FREED;  // I4: after this the link below may overwrite h->size, never h->state

    if (h->cls == CLS_LARGE)
    {
        vlibc_glue_unmap(s, ((struct large_hdr*)s)->length);
    }
    else
    {
        unsigned char* next = free_list[h->cls];
        memcpy(s, &next, sizeof next);
        free_list[h->cls] = s;
    }
}

// a is a power of two: 1 + log2(a)
static unsigned align_code(size_t a)
{
    unsigned code = 1U;

    while (a > 1U)
    {
        a >>= 1U;
        ++code;
    }

    return code;
}

void* vlibc_malloc(size_t size)
{
    vlibc_glue_lock();
    unsigned char* r = allocate(size, 16U, 0U);
    vlibc_glue_unlock();

    if (r == NULL)
    {
        vlibc_glue_enomem();
    }

    return r;
}

void* vlibc_calloc(size_t nmemb, size_t size)
{
    if (size != 0U && nmemb > SIZE_MAX / size)  // the product does not fit
    {
        vlibc_glue_enomem();
        return NULL;
    }

    size_t total = nmemb * size;
    vlibc_glue_lock();
    unsigned char* r = allocate(total, 16U, 0U);
    bool fresh = r != NULL && header_of(r)->cls == CLS_LARGE;  // a new mapping is already zero; a slot may be reused
    vlibc_glue_unlock();

    if (r == NULL)
    {
        vlibc_glue_enomem();
        return NULL;
    }

    if (!fresh)
    {
        memset(r, 0, total);  // the block is the caller's now: no lock needed
    }

    return r;
}

void* vlibc_aligned_alloc(size_t alignment, size_t size)
{
    if (alignment == 0U || (alignment & (alignment - 1U)) != 0U || alignment > ((size_t)1U << ALIGN_MAX_LOG2))
    {
        vlibc_glue_einval();
        return NULL;
    }

    vlibc_glue_lock();
    unsigned char* r = allocate(size, alignment < 16U ? 16U : alignment, align_code(alignment));
    vlibc_glue_unlock();

    if (r == NULL)
    {
        vlibc_glue_enomem();
    }

    return r;
}

void vlibc_free(void* ptr)
{
    if (ptr == NULL)
    {
        return;
    }

    // The frees leave errno unchanged, whatever the lock's calls do on success (POSIX leaves that open).
    int saved = errno;
    vlibc_glue_lock();
    struct header* h = header_of(ptr);

    if (h->state != LIVE)
    {
        misuse();
    }

    release(h);
    vlibc_glue_unlock();
    errno = saved;
}

void vlibc_free_sized(void* ptr, size_t size)
{
    if (ptr == NULL)
    {
        return;
    }

    int saved = errno;
    vlibc_glue_lock();
    struct header* h = header_of(ptr);

    if (h->state != LIVE || h->align != 0U || h->size != size)
    {
        misuse();
    }

    release(h);
    vlibc_glue_unlock();
    errno = saved;
}

void vlibc_free_aligned_sized(void* ptr, size_t alignment, size_t size)
{
    if (ptr == NULL)
    {
        return;
    }

    int saved = errno;
    vlibc_glue_lock();
    struct header* h = header_of(ptr);
    bool power = alignment != 0U && (alignment & (alignment - 1U)) == 0U;

    if (h->state != LIVE || !power || h->align != align_code(alignment) || h->size != size)
    {
        misuse();
    }

    release(h);
    vlibc_glue_unlock();
    errno = saved;
}

void* vlibc_realloc(void* ptr, size_t size)
{
    if (ptr == NULL)
    {
        return vlibc_malloc(size);
    }

    vlibc_glue_lock();
    struct header* h = header_of(ptr);

    if (h->state != LIVE)
    {
        misuse();
    }

    if (size == 0U)  // p stays allocated and unchanged
    {
        vlibc_glue_unlock();
        vlibc_glue_einval();
        return NULL;
    }

    size_t capacity = capacity_of(h);

    if (size > MAX_REQUEST)
    {
        vlibc_glue_unlock();
        vlibc_glue_enomem();
        return NULL;
    }

    // In place when it fits and does not waste more than half (the smallest slot may shrink freely).
    if (size <= capacity && (2U * size >= capacity || h->cls == 0U))
    {
        h->size = size;
        h->align = 0U;
        vlibc_glue_unlock();
        return ptr;
    }

    unsigned char* r = allocate(size, 16U, 0U);

    if (r != NULL)
    {
        memcpy(r, ptr, h->size < size ? h->size : size);
        release(h);
    }

    vlibc_glue_unlock();

    if (r == NULL)
    {
        vlibc_glue_enomem();  // ptr stays allocated and unchanged
    }

    return r;
}
