// Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
// SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
//
// The allocator's glue for POSIX systems (macOS and Linux): one global pthread mutex, errno, and anonymous pages from
// mmap (cerastes decision 0048).  This file is trusted: cerastes cannot read what the system does, and it never
// verifies it.  alloc_glue.h says what each function must do.

// MAP_ANONYMOUS and sysconf are not in strict C23 mode on glibc and on macOS.
#define _DEFAULT_SOURCE 1
#define _DARWIN_C_SOURCE 1

#include "alloc_glue.h"

#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

// One lock for the whole allocator: simple to reason about, and the total order of 7.24.3p2 comes for free.  Sharding
// would need a lock order across the classes and the regions.  A static initializer needs no initialization call, so
// the first allocation of any thread may come first.
static pthread_mutex_t allocator_lock = PTHREAD_MUTEX_INITIALIZER;

// No pthread_atfork handler.  After fork() in a multithreaded process the child may call only async-signal-safe
// functions until it execs (POSIX), and an allocator is not one; a handler that took the lock around fork() would make
// the child's allocations work, at the price of a lock order with every other library's handlers.  vlibc's allocator
// is opt-in (programs call vlibc_malloc by name), so a program that forks and allocates in the child uses the
// platform's malloc, which does have such handlers.

// Ends the program from inside a glue function that runs with the lock held and still has it usable (sysconf or munmap
// failed, not the mutex itself): the lock is released first, so that an abort handler that allocates does not deadlock.
[[noreturn]] static void die_unlocked(void)
{
    pthread_mutex_unlock(&allocator_lock);
    abort();
}

void vlibc_glue_lock(void)
{
    if (pthread_mutex_lock(&allocator_lock) != 0)
    {
        abort();
    }
}

void vlibc_glue_unlock(void)
{
    if (pthread_mutex_unlock(&allocator_lock) != 0)
    {
        abort();
    }
}

void vlibc_glue_enomem(void)
{
    errno = ENOMEM;
}

void vlibc_glue_einval(void)
{
    errno = EINVAL;
}

size_t vlibc_glue_page_size(void)
{
    static size_t cached;  // written under allocator_lock only

    if (cached == 0U)
    {
        long n = sysconf(_SC_PAGESIZE);

        if (n <= 0 || (n & (n - 1)) != 0)
        {
            die_unlocked();
        }

        cached = (size_t)n;
    }

    return cached;
}

unsigned char* vlibc_glue_map(size_t length)
{
    void* p = mmap(NULL, length, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);

    if (p == MAP_FAILED)
    {
        return NULL;
    }

    return p;
}

void vlibc_glue_unmap(unsigned char* p, size_t length)
{
    int saved = errno;

    if (munmap(p, length) != 0)
    {
        die_unlocked();
    }

    errno = saved;
}
