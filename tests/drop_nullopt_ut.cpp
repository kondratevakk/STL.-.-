#include <processing.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

TEST(DropNulloptTest, DropNullopt) {
    std::vector<std::optional<int>> input = {1, std::nullopt, 3, std::nullopt, 5};
    auto result = AsDataFlow(input) | DropNullopt() | AsVector();
    ASSERT_THAT(result, testing::ElementsAre(1, 3, 5));
}
struct TestKV {
    int id;
    std::string name;
    
    bool operator==(const TestKV& other) const {
        return id == other.id && name == other.name;
    }
};

TEST(DropNulloptTest, BasicTest) {
    std::vector<std::optional<int>> data{1, std::nullopt, 2, std::nullopt, 3};
    
    auto result = AsDataFlow(data) | DropNullopt() | AsVector();
    
    ASSERT_THAT(result, testing::ElementsAre(1, 2, 3));
}

TEST(DropNulloptTest, CustomStruct) {
    std::vector<std::optional<TestKV>> data;
    data.push_back(TestKV{1, "Alice"});
    data.push_back(std::nullopt);
    data.push_back(TestKV{2, "Bob"});
    
    auto result = AsDataFlow(data) | DropNullopt() | AsVector();
    
    ASSERT_EQ(result.size(), 2);
    ASSERT_EQ(result[0].id, 1);
    ASSERT_EQ(result[0].name, "Alice");
    ASSERT_EQ(result[1].id, 2);
    ASSERT_EQ(result[1].name, "Bob");
}

TEST(DropNulloptTest, AllNullopt) {
    std::vector<std::optional<int>> data{std::nullopt, std::nullopt};
    
    auto result = AsDataFlow(data) | DropNullopt() | AsVector();
    
    ASSERT_TRUE(result.empty());
}

TEST(DropNulloptTest, NoNullopt) {
    std::vector<std::optional<int>> data{1, 2, 3};
    
    auto result = AsDataFlow(data) | DropNullopt() | AsVector();
    
    ASSERT_THAT(result, testing::ElementsAre(1, 2, 3));
}