// Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
// SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
//
// <vlibc/stdlib.h>: the C library's <stdlib.h> with cerastes contracts (cerastes decision 0030).
//
// The same file is reached two ways (0030 item 3): as <vlibc/stdlib.h> with include/ on the include path, and as
// <stdlib.h> when include/vlibc, the shim directory, comes first on the system include path (cerastes's verify mode,
// or a user's opt-in).  It includes the platform's <stdlib.h> and then redeclares the functions it covers, so the
// platform's declaration stays the first one (0030 item 3, P55).  With an ordinary compiler the contracts expand to
// nothing and the redeclarations are the platform's functions.
//
// Every bodyless declaration with a contract is trusted (0030 item 2) and carries a `cerastes:trusted-contract` tag.

#ifndef VLIBC_STDLIB_H
#define VLIBC_STDLIB_H

#include_next <stdlib.h>
#include <stddef.h>  // size_t and NULL below, even when a program has made the platform's <stdlib.h> a no-op
#include <cerastes.h>

// extern "C", like the platform's declarations: libc++ 18 and 20 include <stdlib.h> from <math.h> inside an extern "C++" { },
// where plain redeclarations would take C++ linkage and conflict with the platform's C linkage (EDG #337; cerastes question 170).
#ifdef __cplusplus
extern "C" {
#endif
// cerastes:trusted-contract vlibc: abort never returns (C23 7.24.4.1)
void abort(void) CERASTES_ENSURES(false);

// cerastes:trusted-contract vlibc: exit never returns (C23 7.24.4.4)
void exit(int status) CERASTES_ENSURES(false);

// cerastes:trusted-contract vlibc: _Exit never returns (C23 7.24.4.5)
void _Exit(int status) CERASTES_ENSURES(false);

// Above, "never returns" is the contract's ensures(false) (0030 item 4), not [[noreturn]]: in C++ the first declaration must carry
// [[noreturn]] if any does ([dcl.attr.noreturn]), and the platform's first has only the GNU __attribute__((__noreturn__)), which Clang
// does not count ("'noreturn' attribute does not appear on the first declaration"); the platform's attribute already tells compilers.

// The malloc family's contracts (malloc, calloc, free; cerastes decision 0047) are trusted until cerastes verifies the
// allocator that vlibc's implementations will provide (cerastes's M4.5d2v); realloc has no contract yet (cerastes decision
// 0065 items 23 and 24: M8).  Every identifier in a contract here is reserved (`__name` parameters, `__r`, `cerastes_*`) or NULL,
// false or true, so that a program's macros cannot change what a contract says.

// cerastes:trusted-contract vlibc: malloc returns NULL or the start of a new allocation of size bytes, its contents indeterminate (C23 7.24.3.6)
void* malloc(size_t __size) CERASTES_REF_TO_UNINIT CERASTES_ENSURES(__r, __r == NULL || cerastes_owns_block(__r, __size));

// cerastes:trusted-contract vlibc: calloc returns NULL or the start of a new allocation of nmemb * size bytes, all zero (C23 7.24.3.2)
void* calloc(size_t __nmemb, size_t __size) CERASTES_ENSURES(__r, __r == NULL || (cerastes_owns_block(__r, __nmemb * __size) && cerastes_zeroed(__r)));

// cerastes:trusted-contract vlibc: free ends the allocation ptr is the start of; free(NULL) does nothing (C23 7.24.3.3)
void free(void* __ptr CERASTES_REF_TO_UNINIT) CERASTES_REQUIRES(__ptr == NULL || cerastes_owns_block(__ptr));

// vlibc's allocator (cerastes decision 0048): the malloc family under vlibc_ names, defined in libvlibc.  It is a heap
// of its own beside the platform's: a block from vlibc_malloc, vlibc_calloc, vlibc_realloc or vlibc_aligned_alloc is
// freed with vlibc_free, vlibc_free_sized or vlibc_free_aligned_sized and never with free, and a block from malloc is
// never freed with vlibc_free.  Every block is aligned for max_align_t, and the functions are thread-safe, in one total
// order (C23 7.24.3p2).  Where C23 leaves a choice or the behaviour undefined:
// - a size of zero (vlibc_malloc(0), vlibc_calloc with a zero product, vlibc_aligned_alloc(a, 0)) gives a new, unique
//   block;
// - vlibc_realloc(p, 0) frees nothing: it returns NULL, sets errno to EINVAL, and p stays allocated, unchanged;
// - vlibc_aligned_alloc supports every power of two up to 2^30 as an alignment, and returns NULL with errno EINVAL for
//   any other;
// - vlibc_free_sized(p, n) aborts unless p's block came from vlibc_malloc, vlibc_calloc or vlibc_realloc with size n,
//   vlibc_free_aligned_sized(p, a, n) unless it came from vlibc_aligned_alloc(a, n), and the three frees abort on a
//   block that is already free, when they can tell;
// - a NULL result for lack of memory sets errno to ENOMEM (POSIX.1-2024), and the frees leave errno unchanged.
// vlibc_malloc, vlibc_calloc and vlibc_free carry malloc's, calloc's and free's contracts token for token, trusted until
// cerastes verifies the allocator.  vlibc_realloc, vlibc_aligned_alloc, vlibc_free_sized and vlibc_free_aligned_sized
// have no contract until their standard names have one (decision 0048 item 2; realloc's comes with cerastes's M8, decision 0065 items 23 and 24).
// The vlibc_ names are in the same extern "C" block as the contracts above (libvlibc defines them with C linkage); the block
// closes after the last of them.  Its `#ifdef __cplusplus` lines are the only conditionals besides the include guard (cerastes
// scripts/vlibc_contracts.py reads every branch as live).

// cerastes:trusted-contract vlibc: vlibc_malloc returns NULL or the start of a new allocation of size bytes in vlibc's heap, its contents indeterminate (C23 7.24.3.6)
void* vlibc_malloc(size_t __size) CERASTES_REF_TO_UNINIT CERASTES_ENSURES(__r, __r == NULL || cerastes_owns_block(__r, __size));

// cerastes:trusted-contract vlibc: vlibc_calloc returns NULL or the start of a new allocation of nmemb * size bytes in vlibc's heap, all zero (C23 7.24.3.2)
void* vlibc_calloc(size_t __nmemb, size_t __size) CERASTES_ENSURES(__r, __r == NULL || (cerastes_owns_block(__r, __nmemb * __size) && cerastes_zeroed(__r)));

// cerastes:trusted-contract vlibc: vlibc_free ends the allocation in vlibc's heap that ptr is the start of; vlibc_free(NULL) does nothing (C23 7.24.3.3)
void vlibc_free(void* __ptr CERASTES_REF_TO_UNINIT) CERASTES_REQUIRES(__ptr == NULL || cerastes_owns_block(__ptr));

void* vlibc_realloc(void* __ptr, size_t __size);
void* vlibc_aligned_alloc(size_t __alignment, size_t __size);
void vlibc_free_sized(void* __ptr, size_t __size);
void vlibc_free_aligned_sized(void* __ptr, size_t __alignment, size_t __size);

#ifdef __cplusplus
}
#endif

#endif  // VLIBC_STDLIB_H
