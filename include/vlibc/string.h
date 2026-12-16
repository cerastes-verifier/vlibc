// Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
// SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
//
// <vlibc/string.h>: the C library's <string.h> with cerastes contracts (cerastes decision 0030; milestone M4.6).
//
// The same file is reached two ways (0030 item 3): as <vlibc/string.h> with include/ on the include path, and as
// <string.h> when include/vlibc, the shim directory, comes first on the system include path (cerastes's verify mode,
// or a user's opt-in).  It includes the platform's <string.h> and then redeclares the functions it covers, so the
// platform's declaration stays the first one (0030 item 3, P55).  With an ordinary compiler the contracts expand to
// nothing and the redeclarations are the platform's functions.
//
// Every bodyless declaration with a contract is trusted (0030 item 2) and carries a `cerastes:trusted-contract` tag.
// The contracts and the helper functions below are the ones of cerastes's record 0075 item 14.

#ifndef VLIBC_STRING_H
#define VLIBC_STRING_H

#include_next <string.h>
#include <stddef.h>  // size_t, even when a program has made the platform's <string.h> a no-op
#include <cerastes.h>

// extern "C", like the platform's declarations: in C++ a plain redeclaration inside a library's extern "C++" { } would
// take C++ linkage and conflict with the platform's C linkage (as for <vlibc/stdlib.h>: EDG #337, cerastes question 170).
// The block holds the helper functions of the contracts, the six standard names and their vlibc_ twins.  Its `#ifdef
// __cplusplus` lines are the only conditionals besides the include guard (cerastes scripts/vlibc_contracts.py reads
// every branch as live).
#ifdef __cplusplus
extern "C" {
#endif
// The helper functions of the contracts below (cerastes decision 0075 item 14).  They are pure functions that only
// contracts apply; no program calls them, and with an ordinary compiler each is an inline function nobody uses.  Every
// identifier in them is reserved, like the contracts' (`__name` parameters, `__vlibc_` functions, `cerastes_*`).
// __vlibc_byte_same's lower bound __i is for __vlibc_bytes_equal's own two ensures; the contracts pass 0.
CERASTES_PURE bool __vlibc_byte_same(size_t __k, const char* __a, const char* __b, size_t __i, size_t __n)
{
    return !(__i <= __k && __k < __n) || __a[__k] == __b[__k];
}

CERASTES_PURE bool __vlibc_byte_is(size_t __k, const char* __s, int __c, size_t __n)
{
    return !(__k < __n) || __s[__k] == (__c > 127 ? __c - 256 : __c);
}

CERASTES_PURE bool __vlibc_bytes_equal(const char* __a, const char* __b, size_t __i, size_t __n) CERASTES_REQUIRES(__i <= __n && cerastes_reads_range(__a, __n) && cerastes_reads_range(__b, __n)) CERASTES_ENSURES(__r, !__r || cerastes_forall(__vlibc_byte_same, __a, __b, __i, __n)) CERASTES_ENSURES(__r, __r || !cerastes_forall(__vlibc_byte_same, __a, __b, __i, __n)) CERASTES_DECREASES(__n - __i)
{
    return __i == __n || (__a[__i] == __b[__i] && __vlibc_bytes_equal(__a, __b, __i + 1, __n));
}

// The names memcpy, memset and strcpy are in parentheses: in C the macOS SDK makes them function-like macros (its
// <string.h> includes <secure/_string.h> whenever _FORTIFY_SOURCE > 0, and <_types.h> defaults it to 2), and no
// function-like macro expands a name that is not followed by `(`.
// A `void*` parameter that a contract hands to a helper or a quantifier is cast to a pointer to plain `char` with the
// parameter's own qualifiers (`(const char*)__s1`, `(char*)__dest`): C++ has no implicit conversion from `void*`
// (EDG #167, cerastes decision 0075 item 12), and C accepts the cast.

// cerastes:trusted-contract vlibc: memcpy copies n bytes from src to dest, which do not overlap, and returns dest (C23 7.26.2.1)
void* (memcpy)(void* __dest CERASTES_MUST_INIT, const void* __src, size_t __n) CERASTES_REQUIRES(cerastes_owns_range(__dest, __n) && cerastes_reads_range(__src, __n)) CERASTES_ENSURES(__r, cerastes_owns_range(__dest, __n) && cerastes_reads_range(__src, __n) && cerastes_forall(__vlibc_byte_same, (char*)__dest, (const char*)__src, (size_t)0, __n) && __r == __dest);

// cerastes:trusted-contract vlibc: memset stores c, converted to unsigned char, in each of the n bytes of s and returns s (C23 7.26.6.1)
void* (memset)(void* __s CERASTES_MUST_INIT, int __c, size_t __n) CERASTES_REQUIRES(-128 <= __c && __c <= 255 && cerastes_owns_range(__s, __n)) CERASTES_ENSURES(__r, cerastes_owns_range(__s, __n) && cerastes_forall(__vlibc_byte_is, (char*)__s, __c, __n) && __r == __s);

// cerastes:trusted-contract vlibc: memcmp returns zero exactly when the first n bytes of s1 and s2 are equal (C23 7.26.4.1)
int memcmp(const void* __s1, const void* __s2, size_t __n) CERASTES_REQUIRES(cerastes_reads_range(__s1, __n) && cerastes_reads_range(__s2, __n)) CERASTES_ENSURES(__r, cerastes_reads_range(__s1, __n) && cerastes_reads_range(__s2, __n) && (__r == 0) == __vlibc_bytes_equal((const char*)__s1, (const char*)__s2, 0, __n));

// cerastes:trusted-contract vlibc: strlen returns the number of characters before the terminating zero of s (C23 7.26.6.4)
size_t strlen(const char* __s) CERASTES_REQUIRES(cerastes_string(__s)) CERASTES_ENSURES(__r, cerastes_string(__s) && __r == cerastes_strlen(__s));

// cerastes:trusted-contract vlibc: strcmp returns zero exactly when the strings s1 and s2 are equal (C23 7.26.4.2)
int strcmp(const char* __s1, const char* __s2) CERASTES_REQUIRES(cerastes_string(__s1) && cerastes_string(__s2)) CERASTES_ENSURES(__r, cerastes_string(__s1) && cerastes_string(__s2) && (__r == 0) == (cerastes_strlen(__s1) == cerastes_strlen(__s2) && __vlibc_bytes_equal(__s1, __s2, 0, cerastes_strlen(__s1))));

// cerastes:trusted-contract vlibc: strcpy copies the string src with its terminating zero to dest, which does not overlap it, and returns dest (C23 7.26.2.4)
char* (strcpy)(char* __dest CERASTES_MUST_INIT, const char* __src) CERASTES_REQUIRES(cerastes_string(__src) && cerastes_owns_range(__dest, cerastes_strlen(__src) + 1)) CERASTES_ENSURES(__r, cerastes_string(__src) && cerastes_owns_range(__dest, cerastes_strlen(__src) + 1) && cerastes_forall(__vlibc_byte_same, __dest, __src, (size_t)0, cerastes_strlen(__src) + 1) && __dest[cerastes_strlen(__src)] == 0 && __r == __dest);

// vlibc's implementations (cerastes decisions 0046 and 0048): the six functions above under vlibc_ names, defined in
// libvlibc (src/string.c), with their standard names' contracts token for token, which cerastes will verify them
// against.  Each behaves as C23 7.26 says of its standard name.  They read and write a byte at a time and call no
// platform function.

// cerastes:trusted-contract vlibc: vlibc_memcpy copies n bytes from src to dest, which do not overlap, and returns dest (C23 7.26.2.1)
void* vlibc_memcpy(void* __dest CERASTES_MUST_INIT, const void* __src, size_t __n) CERASTES_REQUIRES(cerastes_owns_range(__dest, __n) && cerastes_reads_range(__src, __n)) CERASTES_ENSURES(__r, cerastes_owns_range(__dest, __n) && cerastes_reads_range(__src, __n) && cerastes_forall(__vlibc_byte_same, (char*)__dest, (const char*)__src, (size_t)0, __n) && __r == __dest);

// cerastes:trusted-contract vlibc: vlibc_memset stores c, converted to unsigned char, in each of the n bytes of s and returns s (C23 7.26.6.1)
void* vlibc_memset(void* __s CERASTES_MUST_INIT, int __c, size_t __n) CERASTES_REQUIRES(-128 <= __c && __c <= 255 && cerastes_owns_range(__s, __n)) CERASTES_ENSURES(__r, cerastes_owns_range(__s, __n) && cerastes_forall(__vlibc_byte_is, (char*)__s, __c, __n) && __r == __s);

// cerastes:trusted-contract vlibc: vlibc_memcmp returns zero exactly when the first n bytes of s1 and s2 are equal (C23 7.26.4.1)
int vlibc_memcmp(const void* __s1, const void* __s2, size_t __n) CERASTES_REQUIRES(cerastes_reads_range(__s1, __n) && cerastes_reads_range(__s2, __n)) CERASTES_ENSURES(__r, cerastes_reads_range(__s1, __n) && cerastes_reads_range(__s2, __n) && (__r == 0) == __vlibc_bytes_equal((const char*)__s1, (const char*)__s2, 0, __n));

// cerastes:trusted-contract vlibc: vlibc_strlen returns the number of characters before the terminating zero of s (C23 7.26.6.4)
size_t vlibc_strlen(const char* __s) CERASTES_REQUIRES(cerastes_string(__s)) CERASTES_ENSURES(__r, cerastes_string(__s) && __r == cerastes_strlen(__s));

// cerastes:trusted-contract vlibc: vlibc_strcmp returns zero exactly when the strings s1 and s2 are equal (C23 7.26.4.2)
int vlibc_strcmp(const char* __s1, const char* __s2) CERASTES_REQUIRES(cerastes_string(__s1) && cerastes_string(__s2)) CERASTES_ENSURES(__r, cerastes_string(__s1) && cerastes_string(__s2) && (__r == 0) == (cerastes_strlen(__s1) == cerastes_strlen(__s2) && __vlibc_bytes_equal(__s1, __s2, 0, cerastes_strlen(__s1))));

// cerastes:trusted-contract vlibc: vlibc_strcpy copies the string src with its terminating zero to dest, which does not overlap it, and returns dest (C23 7.26.2.4)
char* vlibc_strcpy(char* __dest CERASTES_MUST_INIT, const char* __src) CERASTES_REQUIRES(cerastes_string(__src) && cerastes_owns_range(__dest, cerastes_strlen(__src) + 1)) CERASTES_ENSURES(__r, cerastes_string(__src) && cerastes_owns_range(__dest, cerastes_strlen(__src) + 1) && cerastes_forall(__vlibc_byte_same, __dest, __src, (size_t)0, cerastes_strlen(__src) + 1) && __dest[cerastes_strlen(__src)] == 0 && __r == __dest);

#ifdef __cplusplus
}
#endif

#endif  // VLIBC_STRING_H
