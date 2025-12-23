#include <gtest/gtest.h>
#include "csv_buffer.h"
#include "test_helpers.h"

class CSVBufferTest : public ::testing::Test {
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

TEST_F(CSVBufferTest, Constructor) {
    CSVBuffer buffer(temp_file->filename());
    EXPECT_EQ(temp_file->filename(), buffer.filename);
}

TEST_F(CSVBufferTest, WhichChunk) {
    CSVBuffer buffer(temp_file->filename());
    
    // Test chunk calculation with default chunk size (32)
    EXPECT_EQ(0, buffer.which_chunk(0));   // Line 0 should be in chunk 0
    EXPECT_EQ(0, buffer.which_chunk(31));  // Line 31 should be in chunk 0
    EXPECT_EQ(1, buffer.which_chunk(32));  // Line 32 should be in chunk 1
    EXPECT_EQ(1, buffer.which_chunk(63));  // Line 63 should be in chunk 1
    EXPECT_EQ(2, buffer.which_chunk(64));  // Line 64 should be in chunk 2
}

TEST_F(CSVBufferTest, Reload) {
    CSVBuffer buffer(temp_file->filename());
    
    // Test that reload doesn't throw and maintains state
    buffer.current_line = 10;
    buffer.reload();
    EXPECT_EQ(10, buffer.current_line);
    
    // Test reload with different chunk
    buffer.current_line = 40;
    buffer.reload();
    EXPECT_EQ(40, buffer.current_line);
}

TEST_F(CSVBufferTest, EmptyFile) {
    // Test with empty file
    std::string empty_content = "";
    TempCSVFile empty_file(empty_content);
    
    CSVBuffer buffer(empty_file.filename());
    EXPECT_EQ(0, buffer.which_chunk(0));
}

TEST_F(CSVBufferTest, LargeLineNumbers) {
    CSVBuffer buffer(temp_file->filename());
    
    // Test with very large line numbers
    EXPECT_EQ(1000, buffer.which_chunk(32000));
    EXPECT_EQ(10000, buffer.which_chunk(320000));
}