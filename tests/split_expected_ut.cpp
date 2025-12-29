#include <processing.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <expected>


struct Department {
    std::string name;
    
    explicit Department(const std::string& n) : name(n) {}
    
    bool operator==(const Department& other) const {
        return name == other.name;
    }
};

std::expected<Department, std::string> ParseDepartment(const std::string& str) {
    if (str.empty()) {
        return std::unexpected("Department name is empty");
    }
    if (str.contains(' ')) {
        return std::unexpected("Department name contains space");
    }
    return Department{str};
}


TEST(SplitExpectedTest, SplitExpected) {
    std::vector<std::stringstream> files(1);
    files[0] << "good-department|bad department||another-good-department";

    auto [unexpected_flow, good_flow] = AsDataFlow(files) | Split("|") | Transform(ParseDepartment) | SplitExpected(ParseDepartment);

    std::stringstream unexpected_file;
    unexpected_flow | Write(unexpected_file, '.');

    auto expected_result = good_flow | AsVector();

    ASSERT_EQ(unexpected_file.str(), "Department name contains space.Department name is empty.");
    ASSERT_THAT(expected_result, testing::ElementsAre(Department{"good-department"}, Department{"another-good-department"}));
}

TEST(SplitExpectedTest, ParseValidDepartment) {
    auto parse_dept = [](const std::string& s) -> std::expected<Department, std::string> {
        if (s.empty()) return std::unexpected("Department name is empty");
        if (s.find(' ') != std::string::npos) return std::unexpected("Department name contains space");
        return Department{s};
    };

    auto result = parse_dept("Engineering");
    ASSERT_TRUE(result.has_value());
    ASSERT_EQ(result->name, "Engineering");
}

TEST(SplitExpectedTest, ParseInvalidDepartment) {
    auto parse_dept = [](const std::string& s) -> std::expected<Department, std::string> {
        if (s.empty()) return std::unexpected("Department name is empty");
        if (s.find(' ') != std::string::npos) return std::unexpected("Department name contains space");
        return Department{s};
    };

    auto empty = parse_dept("");
    ASSERT_FALSE(empty.has_value());
    ASSERT_EQ(empty.error(), "Department name is empty");

    auto with_space = parse_dept("HR Department");
    ASSERT_FALSE(with_space.has_value());
    ASSERT_EQ(with_space.error(), "Department name contains space");
}

TEST(SplitExpectedTest, SplitExpectedWithDepartments) {
    auto parse_dept = [](const std::string& s) -> std::expected<Department, std::string> {
        if (s.empty()) return std::unexpected("Empty name");
        if (s.find(' ') != std::string::npos) return std::unexpected("Contains space");
        return Department{s};
    };

    std::vector<std::string> names{"it", "hr dept", "", "finance"};
    auto data_flow = AsDataFlow(names);
    
    auto [errors, good] = data_flow 
        | Transform(parse_dept) 
        | SplitExpected();
    
    std::stringstream error_stream;
    errors | Write(error_stream, '.');
    
    auto good_depts = good | AsVector();
    
    ASSERT_EQ(error_stream.str(), "Contains space.Empty name.");
    ASSERT_THAT(good_depts, testing::ElementsAre(
        Department{"it"}, Department{"finance"}));
}

TEST(SplitExpectedTest, FilterDepartments) {
    std::vector<Department> depts{
        Department{"Engineering"}, 
        Department{"HR"}, 
        Department{"Finance"}, 
        Department{"IT"}
    };
    
    auto result = AsDataFlow(depts)
        | Filter([](const Department& d) { 
            return d.name.length() < 2; 
        })
        | AsVector();
    
    ASSERT_EQ(result.size(), 0); 
}

TEST(SplitExpectedTest, TransformDepartments) {
    std::vector<Department> depts{
        Department{"it"}, 
        Department{"hr"}
    };
    
    auto data_flow = AsDataFlow(depts);
    auto result = data_flow
        | Transform([](const Department& d) { 
            return Department{d.name + "-dept"}; 
        })
        | AsVector();
    
    ASSERT_THAT(result, testing::ElementsAre(
        Department{"it-dept"}, Department{"hr-dept"}));
}

TEST(WriteTest, CustomDelimiter) {
    std::vector<int> data{1, 2, 3};
    std::ostringstream oss;
    AsDataFlow(data) | Write(oss, " -> ");
    ASSERT_EQ(oss.str(), "1 -> 2 -> 3 -> ");
}

TEST(WriteTest, EmptyRange) {
    std::vector<int> data;
    std::ostringstream oss;
    AsDataFlow(data) | Write(oss, ",");
    ASSERT_TRUE(oss.str().empty());
}