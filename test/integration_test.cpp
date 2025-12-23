#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "csv_model.h"
#include "csv_view.h"
#include "csv_controller.h"
#include "test_helpers.h"

class IntegrationTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Create a temporary CSV file for testing
        std::string csv_content = createTestCSV();
        temp_file = std::make_unique<TempCSVFile>(csv_content);
        
        // Initialize model and open the file
        model.Open(temp_file->filename());
        
        // Create view and controller
        view = std::make_unique<CSVView>(model);
        controller = std::make_unique<CSVController>(model, *view);
    }
    
    void TearDown() override {
        model.Close();
        temp_file.reset();
    }
    
    std::unique_ptr<TempCSVFile> temp_file;
    CSVModel model;
    std::unique_ptr<CSVView> view;
    std::unique_ptr<CSVController> controller;
};

TEST_F(IntegrationTest, FullWorkflow) {
    // Test the complete workflow: model -> view -> controller
    
    // 1. Model should be able to open file and provide data
    EXPECT_TRUE(model.is_open());
    EXPECT_EQ(5, model.RowCount()); // 4 data rows + 1 header
    
    // 2. View should be able to display the data
    model.SetViewport(0, 3); // Show header + 2 data rows
    auto visible_rows = view->GetVisibleRows();
    EXPECT_EQ(3, visible_rows.size());
    EXPECT_EQ("id", visible_rows[0][0]);
    EXPECT_EQ("1", visible_rows[1][0]);
    EXPECT_EQ("2", visible_rows[2][0]);
    
    // 3. Controller should be able to navigate
    controller->MoveRows(1); // Move down 1 row
    EXPECT_EQ(1, controller->start_row_);
    
    // Update viewport to see the change
    controller->UpdateViewport();
    visible_rows = view->GetVisibleRows();
    EXPECT_EQ(2, visible_rows.size()); // Now showing 2 data rows (no header)
    EXPECT_EQ("1", visible_rows[0][0]);
    EXPECT_EQ("2", visible_rows[1][0]);
    
    // 4. Test search functionality
    auto search_result = model.FindNext("Bob", 0);
    ASSERT_TRUE(search_result.has_value());
    EXPECT_EQ(2, search_result->row); // Bob is in row 2
    
    // Controller should be able to handle search results
    controller->start_row_ = search_result->row;
    controller->SetCurrentMatch(search_result->row, search_result->col);
    EXPECT_EQ(2, controller->start_row_);
    EXPECT_EQ(2, controller->current_match_row_.value());
    EXPECT_EQ(1, controller->current_match_col_.value()); // name column
}

TEST_F(IntegrationTest, NavigationAndViewport) {
    // Test navigation affects viewport correctly
    
    // Start at beginning
    controller->GoToLine(1);
    controller->UpdateViewport();
    EXPECT_EQ(0, controller->start_row_);
    
    // Move to line 3
    controller->GoToLine(3);
    controller->UpdateViewport();
    EXPECT_EQ(2, controller->start_row_);
    
    // Move down a few rows
    controller->MoveRows(2);
    controller->UpdateViewport();
    EXPECT_EQ(4, controller->start_row_);
    
    // Move back up
    controller->MoveRows(-1);
    controller->UpdateViewport();
    EXPECT_EQ(3, controller->start_row_);
}

TEST_F(IntegrationTest, SearchAndNavigation) {
    // Test search functionality integration
    
    // Find "Alice"
    auto alice_result = model.FindNext("Alice", 0);
    ASSERT_TRUE(alice_result.has_value());
    
    // Navigate to Alice
    controller->start_row_ = alice_result->row;
    controller->SetCurrentMatch(alice_result->row, alice_result->col);
    controller->UpdateViewport();
    
    // Find next occurrence of "example.com" from current position
    auto email_result = model.FindNext("example.com", alice_result->row + 1);
    ASSERT_TRUE(email_result.has_value());
    
    // Navigate to email
    controller->start_row_ = email_result->row;
    controller->SetCurrentMatch(email_result->row, email_result->col);
    controller->UpdateViewport();
    
    // Verify we're at the right position
    EXPECT_EQ(email_result->row, controller->start_row_);
    EXPECT_EQ(email_result->row, controller->current_match_row_.value());
    EXPECT_EQ(email_result->col, controller->current_match_col_.value());
}

TEST_F(IntegrationTest, ViewportEdgeCases) {
    // Test viewport edge cases
    
    // Test going to beginning
    controller->GoToLine(1);
    controller->UpdateViewport();
    EXPECT_EQ(0, controller->start_row_);
    
    // Test going to end
    controller->GoToLine(model.RowCount());
    controller->UpdateViewport();
    EXPECT_EQ(model.RowCount() - 1, controller->start_row_);
    
    // Test going beyond end
    controller->GoToLine(model.RowCount() + 100);
    controller->UpdateViewport();
    EXPECT_EQ(model.RowCount() - 1, controller->start_row_);
    
    // Test going to line 0 (should default to 1)
    controller->GoToLine(0);
    controller->UpdateViewport();
    EXPECT_EQ(0, controller->start_row_);
}

TEST_F(IntegrationTest, LargeFileHandling) {
    // Create a larger CSV file for testing
    std::string large_csv = "id,name,email\n";
    for (int i = 1; i <= 100; ++i) {
        large_csv += std::to_string(i) + ",User" + std::to_string(i) + ",user" + std::to_string(i) + "@example.com\n";
    }
    TempCSVFile large_file(large_csv);
    
    CSVModel large_model;
    large_model.Open(large_file.filename());
    CSVView large_view(large_model);
    CSVController large_controller(large_model, large_view);
    
    // Test navigation in large file
    EXPECT_EQ(101, large_model.RowCount()); // 100 data rows + 1 header
    
    // Go to middle
    large_controller.GoToLine(50);
    large_controller.UpdateViewport();
    EXPECT_EQ(49, large_controller.start_row_);
    
    // Go to end
    large_controller.GoToLine(101);
    large_controller.UpdateViewport();
    EXPECT_EQ(100, large_controller.start_row_);
    
    // Test search in large file
    auto result = large_model.FindNext("User50", 0);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(50, result->row);
    
    large_model.Close();
}

TEST_F(IntegrationTest, DifferentDelimiters) {
    // Test with different delimiters
    
    // Test tab delimiter
    std::string tab_csv = createTestCSVWithDelimiter('\t');
    TempCSVFile tab_file(tab_csv);
    
    CSVModel tab_model;
    EXPECT_TRUE(tab_model.Open(tab_file.filename()));
    EXPECT_EQ('\t', tab_model.delimiter());
    
    auto header = tab_model.GetHeader();
    EXPECT_EQ(3, header.size());
    EXPECT_EQ("id", header[0]);
    EXPECT_EQ("name", header[1]);
    EXPECT_EQ("email", header[2]);
    
    tab_model.Close();
    
    // Test semicolon delimiter
    std::string semicolon_csv = createTestCSVWithDelimiter(';');
    TempCSVFile semicolon_file(semicolon_csv);
    
    CSVModel semicolon_model;
    EXPECT_TRUE(semicolon_model.Open(semicolon_file.filename()));
    EXPECT_EQ(';', semicolon_model.delimiter());
    
    header = semicolon_model.GetHeader();
    EXPECT_EQ(3, header.size());
    EXPECT_EQ("id", header[0]);
    EXPECT_EQ("name", header[1]);
    EXPECT_EQ("email", header[2]);
    
    semicolon_model.Close();
}