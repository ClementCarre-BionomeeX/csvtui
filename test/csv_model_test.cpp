#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "csv_model.h"
#include "test_helpers.h"

class CSVModelTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Create a temporary CSV file for testing
        std::string csv_content = createTestCSV();
        temp_file = std::make_unique<TempCSVFile>(csv_content);
    }
    
    void TearDown() override {
        temp_file.reset();
    }
    
    std::unique_ptr<TempCSVFile> temp_file;
};

TEST_F(CSVModelTest, Constructor) {
    CSVModel model;
    EXPECT_FALSE(model.is_open());
    EXPECT_EQ(',', model.delimiter());
}

TEST_F(CSVModelTest, OpenAndClose) {
    CSVModel model;
    
    // Test opening a valid file
    EXPECT_TRUE(model.Open(temp_file->filename()));
    EXPECT_TRUE(model.is_open());
    
    // Test closing the file
    model.Close();
    EXPECT_FALSE(model.is_open());
    
    // Test opening a non-existent file
    EXPECT_FALSE(model.Open("nonexistent_file.csv"));
    EXPECT_FALSE(model.is_open());
}

TEST_F(CSVModelTest, OpenEmptyFile) {
    CSVModel model;
    
    // Create an empty file
    std::string empty_content = "";
    TempCSVFile empty_file(empty_content);
    
    // Test opening an empty file
    EXPECT_FALSE(model.Open(empty_file.filename()));
    EXPECT_FALSE(model.is_open());
}

TEST_F(CSVModelTest, OpenFileWithOnlyHeader) {
    CSVModel model;
    
    // Create a file with only header
    std::string header_only = "id,name,email\n";
    TempCSVFile header_file(header_only);
    
    // Test opening a file with only header
    EXPECT_TRUE(model.Open(header_file.filename()));
    EXPECT_TRUE(model.is_open());
    
    // Check header
    auto header = model.GetHeader();
    EXPECT_EQ(3, header.size());
    EXPECT_EQ("id", header[0]);
    EXPECT_EQ("name", header[1]);
    EXPECT_EQ("email", header[2]);
    
    model.Close();
}

TEST_F(CSVModelTest, DelimiterDetection) {
    CSVModel model;
    
    // Test comma delimiter (default)
    std::string comma_csv = createTestCSV();
    TempCSVFile comma_file(comma_csv);
    EXPECT_TRUE(model.Open(comma_file.filename()));
    EXPECT_EQ(',', model.delimiter());
    model.Close();
    
    // Test tab delimiter
    std::string tab_csv = createTestCSVWithDelimiter('\t');
    TempCSVFile tab_file(tab_csv);
    EXPECT_TRUE(model.Open(tab_file.filename()));
    EXPECT_EQ('\t', model.delimiter());
    model.Close();
    
    // Test semicolon delimiter
    std::string semicolon_csv = createTestCSVWithDelimiter(';');
    TempCSVFile semicolon_file(semicolon_csv);
    EXPECT_TRUE(model.Open(semicolon_file.filename()));
    EXPECT_EQ(';', model.delimiter());
    model.Close();
    
    // Test pipe delimiter
    std::string pipe_csv = createTestCSVWithDelimiter('|');
    TempCSVFile pipe_file(pipe_csv);
    EXPECT_TRUE(model.Open(pipe_file.filename()));
    EXPECT_EQ('|', model.delimiter());
    model.Close();
}

TEST_F(CSVModelTest, GetHeader) {
    CSVModel model;
    EXPECT_TRUE(model.Open(temp_file->filename()));
    
    auto header = model.GetHeader();
    EXPECT_EQ(3, header.size());
    EXPECT_EQ("id", header[0]);
    EXPECT_EQ("name", header[1]);
    EXPECT_EQ("email", header[2]);
    
    model.Close();
}

TEST_F(CSVModelTest, RowCount) {
    CSVModel model;
    EXPECT_TRUE(model.Open(temp_file->filename()));
    
    // Test row count (should be 4 data rows + 1 header row = 5 total rows)
    EXPECT_EQ(5, model.RowCount());
    EXPECT_TRUE(model.RowCountKnown());
    
    model.Close();
}

TEST_F(CSVModelTest, SetViewportAndGetVisibleRows) {
    CSVModel model;
    EXPECT_TRUE(model.Open(temp_file->filename()));
    
    // Test setting viewport and getting visible rows
    model.SetViewport(0, 2); // Show first 2 rows (header + 1 data row)
    auto visible_rows = model.GetVisibleRows();
    EXPECT_EQ(2, visible_rows.size()); // Header + 1 data row
    
    // Check header
    EXPECT_EQ("id", visible_rows[0][0]);
    EXPECT_EQ("name", visible_rows[0][1]);
    EXPECT_EQ("email", visible_rows[0][2]);
    
    // Check first data row
    EXPECT_EQ("1", visible_rows[1][0]);
    EXPECT_EQ("Alice", visible_rows[1][1]);
    EXPECT_EQ("alice@example.com", visible_rows[1][2]);
    
    // Test viewport starting from row 1 (should show 2 data rows)
    model.SetViewport(1, 2);
    visible_rows = model.GetVisibleRows();
    EXPECT_EQ(2, visible_rows.size()); // 2 data rows
    EXPECT_EQ("1", visible_rows[0][0]);
    EXPECT_EQ("2", visible_rows[1][0]);
    
    model.Close();
}

TEST_F(CSVModelTest, FindNext) {
    CSVModel model;
    EXPECT_TRUE(model.Open(temp_file->filename()));
    
    // Test finding "Alice"
    auto result = model.FindNext("Alice", 0);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(1, result->row); // Alice is in row 1 (0-based index after header)
    EXPECT_EQ(1, result->col); // name column
    EXPECT_EQ(0, result->pos); // position in the string
    
    // Test finding "example.com"
    result = model.FindNext("example.com", 0);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(1, result->row); // First occurrence is in row 1
    EXPECT_EQ(2, result->col); // email column
    
    // Test finding non-existent pattern
    result = model.FindNext("Nonexistent", 0);
    EXPECT_FALSE(result.has_value());
    
    // Test finding from specific start row
    result = model.FindNext("Bob", 2); // Start from row 2
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(2, result->row); // Bob is in row 2
    
    model.Close();
}

TEST_F(CSVModelTest, FindPrev) {
    CSVModel model;
    EXPECT_TRUE(model.Open(temp_file->filename()));
    
    // Test finding previous occurrence of "example.com" from end
    auto result = model.FindPrev("example.com", model.RowCount());
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(4, result->row); // Last row with example.com
    EXPECT_EQ(2, result->col); // email column
    
    // Test finding previous occurrence of "Alice" from row 3
    result = model.FindPrev("Alice", 3);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(1, result->row); // Alice is in row 1
    EXPECT_EQ(1, result->col); // name column
    
    // Test finding non-existent pattern
    result = model.FindPrev("Nonexistent", model.RowCount());
    EXPECT_FALSE(result.has_value());
    
    model.Close();
}

TEST_F(CSVModelTest, SplitLine) {
    CSVModel model;
    
    // Test with comma delimiter
    std::string line = "Alice,Bob,Charlie";
    model.delimiter_ = ',';
    auto tokens = model.SplitLine(line);
    EXPECT_EQ(3, tokens.size());
    EXPECT_EQ("Alice", tokens[0]);
    EXPECT_EQ("Bob", tokens[1]);
    EXPECT_EQ("Charlie", tokens[2]);
    
    // Test with tab delimiter
    std::string tab_line = "Alice\tBob\tCharlie";
    model.delimiter_ = '\t';
    tokens = model.SplitLine(tab_line);
    EXPECT_EQ(3, tokens.size());
    EXPECT_EQ("Alice", tokens[0]);
    EXPECT_EQ("Bob", tokens[1]);
    EXPECT_EQ("Charlie", tokens[2]);
    
    // Test empty line
    std::string empty_line = "";
    tokens = model.SplitLine(empty_line);
    EXPECT_TRUE(tokens.empty());
}

TEST_F(CSVModelTest, LargeFileHandling) {
    CSVModel model;
    
    // Create a larger CSV file
    std::string large_csv = "id,name,email\n";
    for (int i = 1; i <= 1000; ++i) {
        large_csv += std::to_string(i) + ",User" + std::to_string(i) + ",user" + std::to_string(i) + "@example.com\n";
    }
    TempCSVFile large_file(large_csv);
    
    EXPECT_TRUE(model.Open(large_file.filename()));
    EXPECT_EQ(1001, model.RowCount()); // 1000 data rows + 1 header
    
    // Test finding in large file
    auto result = model.FindNext("User500", 0);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(500, result->row);
    
    model.Close();
}