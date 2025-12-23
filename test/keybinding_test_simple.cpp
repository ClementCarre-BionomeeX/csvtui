#include <iostream>
#include <string>
#include <vector>
#include <optional>
#include "csv_model.h"
#include "test_helpers.h"

// Simple test for keybinding-related functionality
// Tests the underlying model functionality that supports keybindings

class KeybindingFunctionalityTest {
public:
    std::unique_ptr<TempCSVFile> temp_file;
    CSVModel model;
    
    void SetUp() {
        // Create a temporary CSV file for testing
        std::string csv_content = createTestCSV();
        temp_file = std::make_unique<TempCSVFile>(csv_content);
        
        // Initialize model and open the file
        model.Open(temp_file->filename());
    }
    
    void TearDown() {
        model.Close();
        temp_file.reset();
    }
    
    void TestSearchFunctionality() {
        // Test search functionality that would be used by '/' keybinding
        std::cout << "Testing search functionality..." << std::endl;
        
        // Test finding existing terms
        auto alice_match = model.FindNext("Alice", 0);
        if (!alice_match) {
            throw std::runtime_error("Search test failed: Should find 'Alice' in test data");
        }
        std::cout << "  ✓ Found 'Alice' at (" << alice_match->row << "," << alice_match->col << ")" << std::endl;
        
        auto bob_match = model.FindNext("Bob", 0);
        if (!bob_match) {
            throw std::runtime_error("Search test failed: Should find 'Bob' in test data");
        }
        std::cout << "  ✓ Found 'Bob' at (" << bob_match->row << "," << bob_match->col << ")" << std::endl;
        
        // Test that search positions are reasonable
        if (alice_match->row > bob_match->row) {
            throw std::runtime_error("Search test failed: Alice should appear before Bob");
        }
        
        // Test FindPrev
        auto prev_match = model.FindPrev("Bob", bob_match->row);
        if (!prev_match) {
            throw std::runtime_error("Search test failed: FindPrev should find Bob at its own position");
        }
        
        // Test searching for non-existent term
        auto no_match = model.FindNext("XYZ123", 0);
        if (no_match) {
            throw std::runtime_error("Search test failed: Should not find 'XYZ123'");
        }
        
        std::cout << "✓ Search functionality test passed" << std::endl;
    }
    
    void TestViewportNavigation() {
        // Test viewport functionality that would be used by navigation keybindings
        std::cout << "Testing viewport navigation..." << std::endl;
        
        // Test basic viewport setting
        model.SetViewport(0, 5);
        auto visible_rows = model.GetVisibleRows();
        
        if (visible_rows.empty()) {
            throw std::runtime_error("Viewport test failed: Should get visible rows");
        }
        std::cout << "  ✓ Got " << visible_rows.size() << " visible rows from viewport (0,5)" << std::endl;
        
        // Test moving viewport
        model.SetViewport(1, 3);
        visible_rows = model.GetVisibleRows();
        
        if (visible_rows.size() != 3) {
            throw std::runtime_error("Viewport test failed: Should get 3 visible rows after move");
        }
        std::cout << "  ✓ Got " << visible_rows.size() << " visible rows from viewport (1,3)" << std::endl;
        
        // Test viewport with different starting positions
        model.SetViewport(2, 2);
        visible_rows = model.GetVisibleRows();
        std::cout << "  ✓ Got " << visible_rows.size() << " visible rows from viewport (2,2)" << std::endl;
        
        std::cout << "✓ Viewport navigation test passed" << std::endl;
    }
    
    void TestRowCount() {
        // Test row count functionality
        std::cout << "Testing row count..." << std::endl;
        
        size_t row_count = model.RowCount();
        
        if (row_count == 0) {
            throw std::runtime_error("Row count test failed: Should have rows in test data");
        }
        
        std::cout << "  ✓ Row count: " << row_count << " rows" << std::endl;
        
        // Test that row count is reasonable for our test data
        if (row_count > 100) { // Our test data has only a few rows
            throw std::runtime_error("Row count test failed: Row count seems too high");
        }
        
        std::cout << "✓ Row count test passed" << std::endl;
    }
    
    void TestHeaderFunctionality() {
        // Test header functionality
        std::cout << "Testing header functionality..." << std::endl;
        
        auto header = model.GetHeader();
        
        if (header.empty()) {
            throw std::runtime_error("Header test failed: Should have header in test data");
        }
        
        std::cout << "  ✓ Header has " << header.size() << " columns" << std::endl;
        
        // Test header content
        if (header.size() >= 3) {
            std::cout << "  ✓ Header columns: " << header[0] << ", " << header[1] << ", " << header[2] << std::endl;
        }
        
        std::cout << "✓ Header functionality test passed" << std::endl;
    }
    
    void TestDataAccess() {
        // Test that we can access the actual data
        std::cout << "Testing data access..." << std::endl;
        
        model.SetViewport(0, 10); // Get plenty of rows
        auto visible_rows = model.GetVisibleRows();
        
        if (visible_rows.empty()) {
            throw std::runtime_error("Data access test failed: No visible rows");
        }
        
        // Look for known data in the visible rows
        bool found_alice = false;
        bool found_bob = false;
        
        for (const auto& row : visible_rows) {
            for (const auto& cell : row) {
                if (cell.find("Alice") != std::string::npos) {
                    found_alice = true;
                }
                if (cell.find("Bob") != std::string::npos) {
                    found_bob = true;
                }
            }
        }
        
        if (!found_alice) {
            throw std::runtime_error("Data access test failed: Should find 'Alice' in visible data");
        }
        if (!found_bob) {
            throw std::runtime_error("Data access test failed: Should find 'Bob' in visible data");
        }
        
        std::cout << "  ✓ Found expected data in visible rows" << std::endl;
        std::cout << "✓ Data access test passed" << std::endl;
    }
};

int main() {
    std::cout << "Running CSVTUI Keybinding Functionality Tests..." << std::endl;
    std::cout << "===============================================" << std::endl;
    std::cout << "Testing underlying functionality used by keybindings..." << std::endl;
    std::cout << std::endl;
    
    try {
        KeybindingFunctionalityTest test;
        test.SetUp();
        
        test.TestSearchFunctionality();
        test.TestViewportNavigation();
        test.TestRowCount();
        test.TestHeaderFunctionality();
        test.TestDataAccess();
        
        test.TearDown();
        
        std::cout << std::endl;
        std::cout << "🎉 All keybinding functionality tests passed! 🎉" << std::endl;
        std::cout << "\nNote: These tests verify the underlying model functionality" << std::endl;
        std::cout << "that supports the keybindings. The actual keybinding event" << std::endl;
        std::cout << "handling is tested through the existing controller tests." << std::endl;
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "\n❌ Test failed: " << e.what() << std::endl;
        return 1;
    }
}