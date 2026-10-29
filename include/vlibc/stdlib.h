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

#include <cerastes.h>

// "Never returns" is the contract's ensures(false) (0030 item 4), not [[noreturn]]: in C++ the first declaration must
// carry [[noreturn]] if any does ([dcl.attr.noreturn]), and the platform's first declaration has only the GNU
// __attribute__((__noreturn__)), which Clang does not count ("'noreturn' attribute does not appear on the first
// declaration").  The platform's attribute already tells ordinary compilers.

// cerastes:trusted-contract vlibc: abort never returns (C23 7.24.4.1)
void abort(void) CERASTES_ENSURES(false);

// cerastes:trusted-contract vlibc: exit never returns (C23 7.24.4.4)
void exit(int status) CERASTES_ENSURES(false);

// cerastes:trusted-contract vlibc: _Exit never returns (C23 7.24.4.5)
void _Exit(int status) CERASTES_ENSURES(false);

#endif  // VLIBC_STDLIB_H
