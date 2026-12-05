#include <print>
#include <expected>
#include <string>
#include <gtest/gtest.h>

std::expected<int, std::string> half(int x){
    if (x % 2 != 0){
        return std::unexpected("odd number");
    }
    return x / 2;
}

TEST(Smoke, Expected){
    EXPECT_EQ(half(6).value(), 3);
    EXPECT_FALSE(half(3).has_value());
}