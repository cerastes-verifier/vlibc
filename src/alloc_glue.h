// Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
// SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
//
// The allocator's glue (cerastes decision 0048, milestone M4.5d2v): everything alloc_core.c needs from the platform.
// The core is portable C23 with no lock, no atomics and no POSIX; this is the one place that knows about threads,
// errno's values and mmap.  alloc_glue_posix.c implements it for macOS and Linux and stays trusted for good (cerastes
// cannot see what mmap does).  These names are private to libvlibc: no header under include/ declares them.

#ifndef VLIBC_ALLOC_GLUE_H
#define VLIBC_ALLOC_GLUE_H

#include <stddef.h>

// Takes the allocator's one global lock.  Every operation of alloc_core.c runs between a lock and an unlock, which is
// what puts the allocation functions in one total order (C23 7.24.3p2).  The lock is not recursive: the core never
// locks twice.  Aborts if the platform's lock fails.
void vlibc_glue_lock(void);

// Releases the lock.  Aborts if the platform's unlock fails.
void vlibc_glue_unlock(void);

// Set errno to ENOMEM or to EINVAL (POSIX.1-2024).  C's <errno.h> defines neither value, so the core cannot.
void vlibc_glue_enomem(void);
void vlibc_glue_einval(void);

// The system's page size, a power of two.  Called with the lock held (the first call caches it).  If the system gives
// none, it releases the lock and aborts.
size_t vlibc_glue_page_size(void);

// A new private anonymous read-write mapping of `length` bytes, which is a multiple of vlibc_glue_page_size().  It is
// aligned to the page size and every byte is zero.  Returns NULL if the system has no memory for it.  Called with the
// lock held.
unsigned char* vlibc_glue_map(size_t length);

// Returns a whole mapping from vlibc_glue_map (`p` and `length` as it gave them) to the system.  Leaves errno
// unchanged (the frees promise that) and, if the system refuses, releases the lock and aborts.  Called with the lock
// held.
void vlibc_glue_unmap(unsigned char* p, size_t length);

#endif  // VLIBC_ALLOC_GLUE_H
