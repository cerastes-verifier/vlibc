// Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
// SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
//
// EXPECT_EQ passes std::string to the library, so this links only if both use the same C++ standard library.

#include <gtest/gtest.h>

TEST(probe, links)
{
    EXPECT_EQ(std::string {"a"}, std::string {"a"});
}

int main(int argc, char** argv)
{
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
