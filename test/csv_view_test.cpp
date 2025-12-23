#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "csv_view.h"
#include "csv_model.h"
#include "test_helpers.h"

class CSVViewTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Create a temporary CSV file for testing
        std::string csv_content = createTestCSV();
        temp_file = std::make_unique<TempCSVFile>(csv_content);
        
        // Initialize model and open the file
        model.Open(temp_file->filename());
        model.SetViewport(0, 3); // Show header + 2 data rows
        
        // Create view
        view = std::make_unique<CSVView>(model);
    }
    
    void TearDown() override {
        model.Close();
        temp_file.reset();
    }
    
    std::unique_ptr<TempCSVFile> temp_file;
    CSVModel model;
    std::unique_ptr<CSVView> view;
};

TEST_F(CSVViewTest, Constructor) {
    // Test that constructor initializes properly
    EXPECT_TRUE(view->IsHeaderPinned());
    EXPECT_TRUE(view->IsHeaderPinned()); // Default should be true
}

TEST_F(CSVViewTest, ToggleHeaderPinned) {
    // Test toggling header pinned state
    EXPECT_TRUE(view->IsHeaderPinned());
    
    view->ToggleHeaderPinned();
    EXPECT_FALSE(view->IsHeaderPinned());
    
    view->ToggleHeaderPinned();
    EXPECT_TRUE(view->IsHeaderPinned());
}

TEST_F(CSVViewTest, ToggleTabularMode) {
    // Note: We can't directly test the tabular mode state since it's private,
    // but we can test that the method doesn't throw
    EXPECT_NO_THROW(view->ToggleTabularMode());
    EXPECT_NO_THROW(view->ToggleTabularMode());
}

TEST_F(CSVViewTest, AdjustColumnOffset) {
    // Test adjusting column offset
    EXPECT_NO_THROW(view->AdjustColumnOffset(1));
    EXPECT_NO_THROW(view->AdjustColumnOffset(-1));
    EXPECT_NO_THROW(view->AdjustColumnOffset(10));
    EXPECT_NO_THROW(view->AdjustColumnOffset(-10));
}

TEST_F(CSVViewTest, SetCommandLine) {
    // Test setting command line
    EXPECT_NO_THROW(view->SetCommandLine(":test", "last"));
    EXPECT_NO_THROW(view->SetCommandLine("", ""));
    EXPECT_NO_THROW(view->SetCommandLine("very long command line that should be handled properly", "previous"));
}

TEST_F(CSVViewTest, SetSearchPattern) {
    // Test setting search pattern
    EXPECT_NO_THROW(view->SetSearchPattern("test"));
    EXPECT_NO_THROW(view->SetSearchPattern(""));
    EXPECT_NO_THROW(view->SetSearchPattern("very long search pattern"));
}

TEST_F(CSVViewTest, SetStartRow) {
    // Test setting start row
    EXPECT_NO_THROW(view->SetStartRow(0));
    EXPECT_NO_THROW(view->SetStartRow(10));
    EXPECT_NO_THROW(view->SetStartRow(100));
}

TEST_F(CSVViewTest, SetCurrentMatch) {
    // Test setting current match
    EXPECT_NO_THROW(view->SetCurrentMatch(1, 1));
    EXPECT_NO_THROW(view->SetCurrentMatch(std::nullopt, std::nullopt));
    EXPECT_NO_THROW(view->SetCurrentMatch(10, 5));
}

TEST_F(CSVViewTest, GetVisibleRows) {
    // Test getting visible rows through the view
    auto visible_rows = view->GetVisibleRows();
    EXPECT_EQ(3, visible_rows.size()); // Header + 2 data rows
    
    // Check header
    EXPECT_EQ("id", visible_rows[0][0]);
    EXPECT_EQ("name", visible_rows[0][1]);
    EXPECT_EQ("email", visible_rows[0][2]);
    
    // Check data rows
    EXPECT_EQ("1", visible_rows[1][0]);
    EXPECT_EQ("Alice", visible_rows[1][1]);
    EXPECT_EQ("alice@example.com", visible_rows[1][2]);
    
    EXPECT_EQ("2", visible_rows[2][0]);
    EXPECT_EQ("Bob", visible_rows[2][1]);
    EXPECT_EQ("bob@example.com", visible_rows[2][2]);
}

TEST_F(CSVViewTest, ComputeColumnWidths) {
    // Create test data with varying column widths
    std::vector<std::vector<std::string>> test_rows = {
        {"short", "medium", "very long column"},
        {"a", "bb", "ccc"},
        {"longer", "short", "medium"}
    };
    
    // Test column width computation
    auto widths = view->ComputeColumnWidths(test_rows);
    EXPECT_EQ(3, widths.size());
    EXPECT_EQ(7, widths[0]);  // "longer" is 6 chars, "very long column" is 17, but we take max per column
    EXPECT_EQ(6, widths[1]);  // "medium" is 6 chars
    EXPECT_EQ(17, widths[2]); // "very long column" is 17 chars
}

TEST_F(CSVViewTest, MaxColumns) {
    // Test max columns computation
    std::vector<std::vector<std::string>> test_rows = {
        {"a", "b", "c"},
        {"d", "e"},
        {"f", "g", "h", "i"}
    };
    
    auto max_cols = view->MaxColumns(test_rows);
    EXPECT_EQ(4, max_cols); // Last row has 4 columns
}

TEST_F(CSVViewTest, EdgeCases) {
    // Test with empty model
    CSVModel empty_model;
    CSVView empty_view(empty_model);
    
    EXPECT_NO_THROW(empty_view.ToggleHeaderPinned());
    EXPECT_NO_THROW(empty_view.ToggleTabularMode());
    EXPECT_NO_THROW(empty_view.AdjustColumnOffset(1));
    EXPECT_NO_THROW(empty_view.SetCommandLine("", ""));
    EXPECT_NO_THROW(empty_view.SetSearchPattern(""));
    EXPECT_NO_THROW(empty_view.SetStartRow(0));
    EXPECT_NO_THROW(empty_view.SetCurrentMatch(std::nullopt, std::nullopt));
    
    // Test with file that has only header
    std::string header_only = "id,name,email\n";
    TempCSVFile header_file(header_only);
    CSVModel header_model;
    header_model.Open(header_file.filename());
    CSVView header_view(header_model);
    
    EXPECT_NO_THROW(header_view.ToggleHeaderPinned());
    EXPECT_NO_THROW(header_view.GetVisibleRows());
}