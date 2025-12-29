#include <processing.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

TEST(WriteTest, Write) {
    std::vector<int> input = {1, 2, 3, 4, 5};
    std::stringstream file_emulator;
    auto result = AsDataFlow(input) | Write(file_emulator, '|');
    ASSERT_EQ(file_emulator.str(), "1|2|3|4|5|");
}

// TEST(SplitExpectedTest, MixedTypes) {
//     auto parse = [](int x) -> std::expected<std::string, std::string> {
//         if (x < 0) return std::unexpected("Negative");
//         if (x > 100) return std::unexpected("Too large");
//         return std::to_string(x);
//     };
    
//     std::vector<int> data{-1, 50, 101, 42};
//     auto [errors, values] = AsDataFlow(data) | Transform(parse) | SplitExpected();
    
//     std::ostringstream error_stream;
//     errors | Write(error_stream, "|");
    
//     auto good = values | AsVector();
    
//     ASSERT_EQ(error_stream.str(), "Negative|Too large|");
//     ASSERT_THAT(good, testing::ElementsAre("50", "42"));
// }