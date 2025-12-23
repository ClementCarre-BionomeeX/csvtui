#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "csv_controller.h"
#include "csv_model.h"
#include "test_helpers.h"

// Mock CSVView for testing
class MockCSVView {
public:
    MOCK_METHOD(void, SetCommandLine, (const std::string& current, const std::string& last), ());
    MOCK_METHOD(void, SetSearchPattern, (const std::string& pattern), ());
    MOCK_METHOD(void, SetStartRow, (size_t start_row), ());
    MOCK_METHOD(void, SetCurrentMatch, (std::optional<size_t> row, std::optional<size_t> col), ());
    MOCK_METHOD(void, AdjustColumnOffset, (int delta), ());
    MOCK_METHOD(void, ToggleHeaderPinned, (), ());
    MOCK_METHOD(void, ToggleTabularMode, (), ());
    MOCK_METHOD(bool, IsHeaderPinned, (), (const,));
    MOCK_METHOD(ftxui::Component, Render, (), ());
};

class CSVControllerTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Create a temporary CSV file for testing
        std::string csv_content = createTestCSV();
        temp_file = std::make_unique<TempCSVFile>(csv_content);
        
        // Initialize model and open the file
        model.Open(temp_file->filename());
        
        // Create controller with mock view
        controller = std::make_unique<CSVController>(model, mock_view);
    }
    
    void TearDown() override {
        model.Close();
        temp_file.reset();
    }
    
    std::unique_ptr<TempCSVFile> temp_file;
    CSVModel model;
    MockCSVView mock_view;
    std::unique_ptr<CSVController> controller;
};

TEST_F(CSVControllerTest, Constructor) {
    // Test that constructor initializes properly
    EXPECT_EQ(0, model.GetVisibleRows().size()); // No viewport set yet
    
    // Set viewport to see some data
    model.SetViewport(0, 2);
    EXPECT_EQ(2, model.GetVisibleRows().size());
}

TEST_F(CSVControllerTest, MoveRows) {
    // Test moving rows down
    controller->MoveRows(1);
    EXPECT_EQ(1, controller->start_row_);
    
    // Test moving rows up
    controller->MoveRows(-1);
    EXPECT_EQ(0, controller->start_row_);
    
    // Test moving multiple rows
    controller->MoveRows(5);
    EXPECT_EQ(5, controller->start_row_);
    
    // Test moving beyond bounds
    controller->MoveRows(1000);
    // Should not exceed row count
    EXPECT_LE(controller->start_row_, model.RowCount());
}

TEST_F(CSVControllerTest, GoToLine) {
    // Test going to line 1 (should be row 0)
    controller->GoToLine(1);
    EXPECT_EQ(0, controller->start_row_);
    
    // Test going to line 5 (should be row 4)
    controller->GoToLine(5);
    EXPECT_EQ(4, controller->start_row_);
    
    // Test going to line beyond file size
    controller->GoToLine(1000);
    EXPECT_EQ(model.RowCount() - 1, controller->start_row_);
    
    // Test going to line 0 (should default to 1)
    controller->GoToLine(0);
    EXPECT_EQ(0, controller->start_row_);
}

TEST_F(CSVControllerTest, UpdateViewport) {
    // Test that UpdateViewport sets the model viewport correctly
    controller->start_row_ = 2;
    controller->UpdateViewport();
    
    // The model should now have the correct viewport
    auto visible_rows = model.GetVisibleRows();
    EXPECT_EQ("2", visible_rows[0][0]); // Should show row starting from index 2
}

TEST_F(CSVControllerTest, SetCurrentMatch) {
    // Test setting current match
    controller->SetCurrentMatch(1, 1);
    EXPECT_EQ(1, controller->current_match_row_.value());
    EXPECT_EQ(1, controller->current_match_col_.value());
    
    // Test clearing match
    controller->ClearCurrentMatch();
    EXPECT_FALSE(controller->current_match_row_.has_value());
    EXPECT_FALSE(controller->current_match_col_.has_value());
}

TEST_F(CSVControllerTest, SearchFunctionality) {
    // Test search mode
    EXPECT_FALSE(controller->search_mode_);
    
    // Simulate entering search mode
    controller->search_mode_ = true;
    controller->search_buffer_ = "Alice";
    
    // Test finding a match
    auto match = model.FindNext("Alice", 0);
    ASSERT_TRUE(match.has_value());
    
    // Simulate what would happen after a successful search
    controller->start_row_ = match->row;
    controller->last_search_ = "Alice";
    controller->SetCurrentMatch(match->row, match->col);
    
    EXPECT_EQ(match->row, controller->start_row_);
    EXPECT_EQ("Alice", controller->last_search_.value());
    EXPECT_EQ(match->row, controller->current_match_row_.value());
    EXPECT_EQ(match->col, controller->current_match_col_.value());
}

TEST_F(CSVControllerTest, CommandBuffer) {
    // Test command buffer accumulation
    controller->command_buffer_ = "";
    controller->pending_count_ = 0;
    
    // Simulate typing "5gg"
    controller->pending_count_ = 5;
    controller->command_buffer_ = "5";
    controller->awaiting_second_g_ = true;
    
    // Simulate second 'g'
    controller->GoToLine(5);
    
    EXPECT_EQ(4, controller->start_row_); // Line 5 should go to row 4 (0-based)
    EXPECT_EQ("5gg", controller->last_command_);
}

TEST_F(CSVControllerTest, NavigationCommands) {
    // Test 'j' command (move down)
    size_t initial_row = controller->start_row_;
    controller->MoveRows(1);
    EXPECT_EQ(initial_row + 1, controller->start_row_);
    
    // Test 'k' command (move up)
    controller->MoveRows(-1);
    EXPECT_EQ(initial_row, controller->start_row_);
    
    // Test 'G' command (go to end)
    controller->GoToLine(model.RowCount());
    EXPECT_EQ(model.RowCount() - 1, controller->start_row_);
}