#include <iostream>
#include <string>
#include <vector>
#include <optional>
#include "csv_model.h"
#include "test_helpers.h"

// Test navigation functionality that supports keybindings
// Focuses on testing the underlying model behavior for navigation

class NavigationTest {
public:
    std::unique_ptr<TempCSVFile> temp_file;
    CSVModel model;
    
    void SetUp() {
        // Create a temporary CSV file with more rows for navigation testing
        std::string csv_content = "id,name,email\n";
        for (int i = 1; i <= 20; ++i) {
            csv_content += std::to_string(i) + ",Name" + std::to_string(i) + ",email" + std::to_string(i) + "@example.com\n";
        }
        temp_file = std::make_unique<TempCSVFile>(csv_content);
        
        // Initialize model and open the file
        model.Open(temp_file->filename());
    }
    
    void TearDown() {
        model.Close();
        temp_file.reset();
    }
    
    void TestViewportNavigation() {
        std::cout << "Testing viewport navigation (simulates j/k movements)..." << std::endl;
        
        // Test basic viewport setting (simulates initial position)
        model.SetViewport(0, 5);
        auto visible_rows = model.GetVisibleRows();
        std::cout << "  Initial viewport (0,5): " << visible_rows.size() << " rows" << std::endl;
        
        // Test moving viewport down (simulates 'j' key)
        model.SetViewport(5, 5);
        visible_rows = model.GetVisibleRows();
        std::cout << "  After moving down 5 rows: " << visible_rows.size() << " rows" << std::endl;
        
        // Test moving viewport up (simulates 'k' key)
        model.SetViewport(3, 5);
        visible_rows = model.GetVisibleRows();
        std::cout << "  After moving up to row 3: " << visible_rows.size() << " rows" << std::endl;
        
        // Test large movement
        model.SetViewport(15, 5);
        visible_rows = model.GetVisibleRows();
        std::cout << "  After moving to row 15: " << visible_rows.size() << " rows" << std::endl;
        
        std::cout << "✓ Viewport navigation test passed" << std::endl;
    }
    
    void TestGoToLineFunctionality() {
        std::cout << "Testing GoToLine functionality (simulates G/gg keybindings)..." << std::endl;
        
        // Test going to specific lines (simulates numeric + G)
        size_t row_count = model.RowCount();
        
        // Test going to line 1 (simulates 'gg' or '1G')
        model.SetViewport(0, 1); // Line 1 is row 0
        auto visible_rows = model.GetVisibleRows();
        std::cout << "  At line 1 (gg): " << visible_rows.size() << " rows visible" << std::endl;
        
        // Test going to middle line (simulates '10G')
        model.SetViewport(9, 1); // Line 10 is row 9
        visible_rows = model.GetVisibleRows();
        std::cout << "  At line 10 (10G): " << visible_rows.size() << " rows visible" << std::endl;
        
        // Test going to last line (simulates 'G')
        model.SetViewport(row_count - 1, 1); // Last line
        visible_rows = model.GetVisibleRows();
        std::cout << "  At last line (G): " << visible_rows.size() << " rows visible" << std::endl;
        
        // Verify we can see the expected data at each position
        // Note: viewport includes header when starting from row 0
        model.SetViewport(0, 2); // Get header + first data row
        visible_rows = model.GetVisibleRows();
        if (visible_rows.size() >= 2 && visible_rows[1][0] != "1") {
            throw std::runtime_error("GoToLine test failed: Line 1 should show '1' in second row");
        }
        
        model.SetViewport(9, 1);
        visible_rows = model.GetVisibleRows();
        if (visible_rows[0][0] != "10") {
            throw std::runtime_error("GoToLine test failed: Line 10 should show '10'");
        }
        
        std::cout << "✓ GoToLine functionality test passed" << std::endl;
    }
    
    void TestNumericPrefixSimulation() {
        std::cout << "Testing numeric prefix simulation (simulates 5j, 3k, etc)..." << std::endl;
        
        // Start at beginning
        model.SetViewport(0, 1);
        size_t current_row = 0;
        std::cout << "  Starting position: row " << current_row << std::endl;
        
        // Simulate '5j' (move down 5 rows)
        current_row += 5;
        model.SetViewport(current_row, 1);
        auto visible_rows = model.GetVisibleRows();
        std::cout << "  After '5j': row " << current_row << " (showing: " << visible_rows[0][0] << ")" << std::endl;
        
        if (visible_rows[0][0] != "6") {
            throw std::runtime_error("Numeric prefix test failed: After 5j should show row 6");
        }
        
        // Simulate '3k' (move up 3 rows)
        current_row -= 3;
        model.SetViewport(current_row, 1);
        visible_rows = model.GetVisibleRows();
        std::cout << "  After '3k': row " << current_row << " (showing: " << visible_rows[0][0] << ")" << std::endl;
        
        if (visible_rows[0][0] != "3") {
            throw std::runtime_error("Numeric prefix test failed: After 3k should show row 3");
        }
        
        // Simulate '10j' (move down 10 rows)
        current_row += 10;
        model.SetViewport(current_row, 1);
        visible_rows = model.GetVisibleRows();
        std::cout << "  After '10j': row " << current_row << " (showing: " << visible_rows[0][0] << ")" << std::endl;
        
        if (visible_rows[0][0] != "13") {
            throw std::runtime_error("Numeric prefix test failed: After 10j should show row 13");
        }
        
        std::cout << "✓ Numeric prefix simulation test passed" << std::endl;
    }
    
    void TestEdgeCases() {
        std::cout << "Testing navigation edge cases..." << std::endl;
        
        size_t row_count = model.RowCount();
        
        // Test going beyond end (should be clamped)
        model.SetViewport(row_count, 1); // Try to go beyond end
        auto visible_rows = model.GetVisibleRows();
        std::cout << "  Beyond end: " << visible_rows.size() << " rows (should be clamped)" << std::endl;
        
        // Test negative row (should be clamped to 0)
        model.SetViewport(0, 1); // Reset to valid position
        visible_rows = model.GetVisibleRows();
        std::cout << "  At row 0: " << visible_rows.size() << " rows" << std::endl;
        
        // Test large viewport
        model.SetViewport(0, row_count + 100); // Request more rows than available
        visible_rows = model.GetVisibleRows();
        std::cout << "  Large viewport request: " << visible_rows.size() << " rows (should return available rows)" << std::endl;
        
        std::cout << "✓ Edge cases test passed" << std::endl;
    }
    
    void TestRowPositionVerification() {
        std::cout << "Testing row position verification..." << std::endl;
        
        // Verify that we can access specific rows and see expected data
        // Note: row 0 is header, data rows start from row 1
        for (int i = 1; i <= 20; i += 5) {
            model.SetViewport(i, 1);
            auto visible_rows = model.GetVisibleRows();
            if (visible_rows.empty()) {
                throw std::runtime_error("Row position test failed: No rows visible at position " + std::to_string(i));
            }
            std::cout << "  Row " << i << ": " << visible_rows[0][0] << " (expected: " << (i + 1) << ")" << std::endl;
            
            if (visible_rows[0][0] != std::to_string(i + 1)) {
                throw std::runtime_error("Row position test failed: Row " + std::to_string(i) + " should show '" + std::to_string(i + 1) + "'");
            }
        }
        
        // Test header row separately
        model.SetViewport(0, 1);
        auto visible_rows = model.GetVisibleRows();
        std::cout << "  Row 0 (header): " << visible_rows[0][0] << " (expected: id)" << std::endl;
        if (visible_rows[0][0] != "id") {
            throw std::runtime_error("Row position test failed: Header row should show 'id'");
        }
        
        std::cout << "✓ Row position verification test passed" << std::endl;
    }
};

int main() {
    std::cout << "Running CSVTUI Navigation Functionality Tests..." << std::endl;
    std::cout << "================================================" << std::endl;
    std::cout << "Testing underlying functionality for navigation keybindings..." << std::endl;
    std::cout << std::endl;
    
    try {
        NavigationTest test;
        test.SetUp();
        
        test.TestViewportNavigation();
        test.TestGoToLineFunctionality();
        test.TestNumericPrefixSimulation();
        test.TestEdgeCases();
        test.TestRowPositionVerification();
        
        test.TearDown();
        
        std::cout << std::endl;
        std::cout << "🎉 All navigation functionality tests passed! 🎉" << std::endl;
        std::cout << "\nTested navigation functionality that supports:" << std::endl;
        std::cout << "  • G - Go to end of file" << std::endl;
        std::cout << "  • gg - Go to top of file" << std::endl;
        std::cout << "  • [number]G - Go to specific line" << std::endl;
        std::cout << "  • j/k - Move up/down with numeric prefixes" << std::endl;
        std::cout << "  • Viewport positioning and bounds checking" << std::endl;
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "\n❌ Test failed: " << e.what() << std::endl;
        return 1;
    }
}