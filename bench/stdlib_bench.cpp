// Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
// SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
//
// vlibc's allocator beside the platform's: the same benchmark over each family's functions.

#include <vlibc/stdlib.h>

#include <benchmark/benchmark.h>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

// One block allocated and freed: 32752 is the largest small block, 32753 the smallest with a mapping of its own.
template <void* (*allocate)(std::size_t), void (*release)(void*)>
void allocate_free(benchmark::State& state)
{
    const std::size_t size {static_cast<std::size_t>(state.range(0))};

    for (auto _ : state)
    {
        void* p {allocate(size)};
        benchmark::DoNotOptimize(p);
        release(p);
    }
}

// 1000 blocks alive at once, then all freed.
template <void* (*allocate)(std::size_t), void (*release)(void*)>
void allocate_free_many(benchmark::State& state)
{
    const std::size_t size {static_cast<std::size_t>(state.range(0))};
    std::vector<void*> blocks(1000U);

    for (auto _ : state)
    {
        for (void*& p : blocks)
        {
            p = allocate(size);
        }

        benchmark::DoNotOptimize(blocks.data());
        benchmark::ClobberMemory();

        for (void* p : blocks)
        {
            release(p);
        }
    }

    state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(blocks.size()));
}

template <void* (*allocate)(std::size_t, std::size_t), void (*release)(void*)>
void zero_allocate_free(benchmark::State& state)
{
    const std::size_t size {static_cast<std::size_t>(state.range(0))};

    for (auto _ : state)
    {
        void* p {allocate(1U, size)};
        benchmark::DoNotOptimize(p);
        release(p);
    }
}

// A block that grows from 16 bytes to 64 KiB by doubling.
template <void* (*allocate)(std::size_t), void* (*reallocate)(void*, std::size_t), void (*release)(void*)>
void grow(benchmark::State& state)
{
    for (auto _ : state)
    {
        void* p {allocate(16U)};

        for (std::size_t size {32U}; size <= 65536U; size *= 2U)
        {
            p = reallocate(p, size);
            benchmark::DoNotOptimize(p);
        }

        release(p);
    }
}

BENCHMARK(allocate_free<malloc, free>)->Name("malloc")->Arg(16)->Arg(1024)->Arg(32752)->Arg(32753);
BENCHMARK(allocate_free<vlibc_malloc, vlibc_free>)->Name("vlibc_malloc")->Arg(16)->Arg(1024)->Arg(32752)->Arg(32753);

// The allocator has one global lock: the cost under contention.
BENCHMARK(allocate_free<malloc, free>)->Name("malloc")->Arg(64)->Threads(8)->UseRealTime();
BENCHMARK(allocate_free<vlibc_malloc, vlibc_free>)->Name("vlibc_malloc")->Arg(64)->Threads(8)->UseRealTime();

BENCHMARK(allocate_free_many<malloc, free>)->Name("malloc_many")->Arg(16)->Arg(1024);
BENCHMARK(allocate_free_many<vlibc_malloc, vlibc_free>)->Name("vlibc_malloc_many")->Arg(16)->Arg(1024);

BENCHMARK(zero_allocate_free<calloc, free>)->Name("calloc")->Arg(16)->Arg(1024)->Arg(32752);
BENCHMARK(zero_allocate_free<vlibc_calloc, vlibc_free>)->Name("vlibc_calloc")->Arg(16)->Arg(1024)->Arg(32752);

BENCHMARK(grow<malloc, realloc, free>)->Name("realloc");
BENCHMARK(grow<vlibc_malloc, vlibc_realloc, vlibc_free>)->Name("vlibc_realloc");

}  // namespace
