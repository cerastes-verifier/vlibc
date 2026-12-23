// Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
// SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
//
// SetLabel passes std::string to the library, so this links only if both use the same C++ standard library.

#include <benchmark/benchmark.h>

#include <string>

static void probe(benchmark::State& state)
{
    for (auto _ : state)
    {
    }
    state.SetLabel(std::string {"a"});
}
BENCHMARK(probe);

int main(int argc, char** argv)
{
    benchmark::Initialize(&argc, argv);
    benchmark::RunSpecifiedBenchmarks();
}
