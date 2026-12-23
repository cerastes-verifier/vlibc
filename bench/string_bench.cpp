// Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
// SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
//
// vlibc's <string.h> functions beside the platform's: the same benchmark over each.  At -O2 and above a compiler may
// turn a loop of src/string.c into a call of the platform's function (GCC does for vlibc_memset and vlibc_strlen, Clang
// for vlibc_strlen); the two are then the same code.
//
// The functions are called through volatile pointers, so that the compiler neither folds nor inlines the standard names.

#include <vlibc/string.h>

#include <benchmark/benchmark.h>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

void set_bytes(benchmark::State& state, std::size_t size)
{
    state.SetBytesProcessed(state.iterations() * static_cast<std::int64_t>(size));
}

void length(benchmark::State& state, size_t (*function)(const char*))
{
    size_t (*volatile call)(const char*) {function};
    const std::size_t size {static_cast<std::size_t>(state.range(0))};
    std::vector<char> text(size + 1U, 'a');
    text[size] = '\0';

    for (auto _ : state)
    {
        benchmark::DoNotOptimize(call(text.data()));
    }

    set_bytes(state, size);
}

void copy(benchmark::State& state, void* (*function)(void*, const void*, size_t))
{
    void* (*volatile call)(void*, const void*, size_t) {function};
    const std::size_t size {static_cast<std::size_t>(state.range(0))};
    const std::vector<char> from(size, 'a');
    std::vector<char> to(size);

    for (auto _ : state)
    {
        call(to.data(), from.data(), size);
        benchmark::ClobberMemory();
    }

    set_bytes(state, size);
}

void copy_string(benchmark::State& state, char* (*function)(char*, const char*))
{
    char* (*volatile call)(char*, const char*) {function};
    const std::size_t size {static_cast<std::size_t>(state.range(0))};
    std::vector<char> from(size + 1U, 'a');
    from[size] = '\0';
    std::vector<char> to(size + 1U);

    for (auto _ : state)
    {
        call(to.data(), from.data());
        benchmark::ClobberMemory();
    }

    set_bytes(state, size);
}

// Equal operands: the whole range is compared.
void compare(benchmark::State& state, int (*function)(const void*, const void*, size_t))
{
    int (*volatile call)(const void*, const void*, size_t) {function};
    const std::size_t size {static_cast<std::size_t>(state.range(0))};
    const std::vector<char> a(size, 'a');
    const std::vector<char> b(size, 'a');

    for (auto _ : state)
    {
        benchmark::DoNotOptimize(call(a.data(), b.data(), size));
    }

    set_bytes(state, size);
}

void compare_strings(benchmark::State& state, int (*function)(const char*, const char*))
{
    int (*volatile call)(const char*, const char*) {function};
    const std::size_t size {static_cast<std::size_t>(state.range(0))};
    std::vector<char> a(size + 1U, 'a');
    a[size] = '\0';
    const std::vector<char> b {a};

    for (auto _ : state)
    {
        benchmark::DoNotOptimize(call(a.data(), b.data()));
    }

    set_bytes(state, size);
}

void set(benchmark::State& state, void* (*function)(void*, int, size_t))
{
    void* (*volatile call)(void*, int, size_t) {function};
    const std::size_t size {static_cast<std::size_t>(state.range(0))};
    std::vector<char> to(size);

    for (auto _ : state)
    {
        call(to.data(), 'a', size);
        benchmark::ClobberMemory();
    }

    set_bytes(state, size);
}

BENCHMARK_CAPTURE(length, strlen, strlen)->Name("strlen")->RangeMultiplier(8)->Range(8, 4096);
BENCHMARK_CAPTURE(length, vlibc_strlen, vlibc_strlen)->Name("vlibc_strlen")->RangeMultiplier(8)->Range(8, 4096);
BENCHMARK_CAPTURE(copy, memcpy, memcpy)->Name("memcpy")->RangeMultiplier(8)->Range(8, 4096);
BENCHMARK_CAPTURE(copy, vlibc_memcpy, vlibc_memcpy)->Name("vlibc_memcpy")->RangeMultiplier(8)->Range(8, 4096);
BENCHMARK_CAPTURE(copy_string, strcpy, strcpy)->Name("strcpy")->RangeMultiplier(8)->Range(8, 4096);
BENCHMARK_CAPTURE(copy_string, vlibc_strcpy, vlibc_strcpy)->Name("vlibc_strcpy")->RangeMultiplier(8)->Range(8, 4096);
BENCHMARK_CAPTURE(compare, memcmp, memcmp)->Name("memcmp")->RangeMultiplier(8)->Range(8, 4096);
BENCHMARK_CAPTURE(compare, vlibc_memcmp, vlibc_memcmp)->Name("vlibc_memcmp")->RangeMultiplier(8)->Range(8, 4096);
BENCHMARK_CAPTURE(compare_strings, strcmp, strcmp)->Name("strcmp")->RangeMultiplier(8)->Range(8, 4096);
BENCHMARK_CAPTURE(compare_strings, vlibc_strcmp, vlibc_strcmp)->Name("vlibc_strcmp")->RangeMultiplier(8)->Range(8, 4096);
BENCHMARK_CAPTURE(set, memset, memset)->Name("memset")->RangeMultiplier(8)->Range(8, 4096);
BENCHMARK_CAPTURE(set, vlibc_memset, vlibc_memset)->Name("vlibc_memset")->RangeMultiplier(8)->Range(8, 4096);

}  // namespace
