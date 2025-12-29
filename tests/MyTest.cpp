#include <gtest/gtest.h>
#include <filesystem>
#include <vector>
#include <fstream>
#include <sstream>
#include "processing.h"

namespace fs = std::filesystem;

TEST(DirTest, EmptyDirectory) {
    fs::create_directory("empty_dir");
    auto files = Dir("empty_dir", false) | AsVector();
    ASSERT_TRUE(files.empty());
    fs::remove_all("empty_dir");
}

TEST(OpenFilesTest, NonExistentFile) {
    fs::create_directory("test_temp");
    std::ofstream("test_temp/real_file.txt") << "content";
    std::vector<fs::directory_entry> files{
        fs::directory_entry("test_temp/real_file.txt"),
        fs::directory_entry("test_temp/nonexistent_file.txt")
    };
    auto pipeline = AsDataFlow(files) | OpenFiles();
    auto it = pipeline.begin();
    ASSERT_NO_THROW(*it);
    ++it;
    ASSERT_THROW(*it, std::runtime_error);
    fs::remove_all("test_temp");
}

TEST(SplitTest, EmptyInput) {
    std::vector<std::string> inputs{""};
    auto result = AsDataFlow(inputs) | Split(",") | AsVector();
    ASSERT_EQ(result.size(), 1);
    ASSERT_TRUE(result[0].empty());
}

TEST(SplitTest, EmptyStreamInput) {
    fs::create_directory("test_temp");
    std::ofstream("test_temp/empty_file.txt");
    auto pipeline = Dir("test_temp", false) 
                  | OpenFiles() 
                  | Split(",") 
                  | AsVector();
    ASSERT_EQ(pipeline.size(), 1);
    ASSERT_TRUE(pipeline[0].empty());
    fs::remove_all("test_temp");
}

TEST(JoinTest, EmptyRightRange) {
    std::vector<KV<int, std::string>> data1{{1, "a"}, {2, "b"}};
    std::vector<KV<int, std::string>> data2;
    
    auto result = AsDataFlow(data1) | Join(AsDataFlow(data2)) | AsVector();
    ASSERT_EQ(result.size(), 2);
    ASSERT_FALSE(result[0].joined.has_value());
    ASSERT_FALSE(result[1].joined.has_value());
}

