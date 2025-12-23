#include <iostream>
#include <string>
#include <vector>
#include <stdexcept>
#include <functional>
#include <fstream>
#include <cstdlib>
#include "csv_buffer.h"
#include "csv_model.h"
#include "test_helpers.h"

class ExpandedTestRunner {
public:
    struct TestResult {
        std::string test_name;
        bool passed;
        std::string message;
    };
    
    void run_test(const std::string& name, std::function<void()> test_func) {
        try {
            test_func();
            results_.push_back({name, true, ""});
            std::cout << "✓ " << name << " PASSED\n";
            passed_++;
        } catch (const std::exception& e) {
            results_.push_back({name, false, e.what()});
            std::cout << "✗ " << name << " FAILED: " << e.what() << "\n";
            failed_++;
        } catch (...) {
            results_.push_back({name, false, "Unknown error"});
            std::cout << "✗ " << name << " FAILED: Unknown error\n";
            failed_++;
        }
    }
    
    void print_summary() {
        std::cout << "\n";
        for (int i = 0; i < 50; i++) std::cout << "=";
        std::cout << "\n";
        std::cout << "Test Summary: " << passed_ << " passed, " << failed_ << " failed\n";
        std::cout << "Total tests: " << (passed_ + failed_) << "\n";
        
        if (failed_ > 0) {
            std::cout << "\nFailed tests:\n";
            for (const auto& result : results_) {
                if (!result.passed) {
                    std::cout << "  ✗ " << result.test_name << ": " << result.message << "\n";
                }
            }
        } else {
            std::cout << "\n🎉 All tests passed! 🎉\n";
        }
        for (int i = 0; i < 50; i++) std::cout << "=";
        std::cout << "\n";
    }
    
    bool all_passed() const { return failed_ == 0; }
    
private:
    std::vector<TestResult> results_;
    int passed_ = 0;
    int failed_ = 0;
};

// ============================================================================
// CSVBuffer Tests - Expanded
// ============================================================================

void test_csv_buffer_constructor_basic() {
    TempCSVFile temp_file(createTestCSV());
    CSVBuffer buffer(temp_file.filename());
    if (buffer.which_chunk(0) != 0) throw std::runtime_error("Basic constructor failed");
}

void test_csv_buffer_constructor_empty_file() {
    TempCSVFile temp_file("");
    CSVBuffer buffer(temp_file.filename());
    if (buffer.which_chunk(0) != 0) throw std::runtime_error("Empty file constructor failed");
}

void test_csv_buffer_constructor_large_filename() {
    std::string long_filename(256, 'a');
    // Note: This might not work on all systems due to filename length limits
    // but we test the buffer can handle long filenames in memory
    CSVBuffer buffer(long_filename);
    if (buffer.which_chunk(0) != 0) throw std::runtime_error("Long filename constructor failed");
}

void test_csv_buffer_which_chunk_zero() {
    TempCSVFile temp_file(createTestCSV());
    CSVBuffer buffer(temp_file.filename());
    if (buffer.which_chunk(0) != 0) throw std::runtime_error("which_chunk(0) should be 0");
}

void test_csv_buffer_which_chunk_boundary_31() {
    TempCSVFile temp_file(createTestCSV());
    CSVBuffer buffer(temp_file.filename());
    if (buffer.which_chunk(31) != 0) throw std::runtime_error("which_chunk(31) should be 0");
}

void test_csv_buffer_which_chunk_boundary_32() {
    TempCSVFile temp_file(createTestCSV());
    CSVBuffer buffer(temp_file.filename());
    if (buffer.which_chunk(32) != 1) throw std::runtime_error("which_chunk(32) should be 1");
}

void test_csv_buffer_which_chunk_boundary_63() {
    TempCSVFile temp_file(createTestCSV());
    CSVBuffer buffer(temp_file.filename());
    if (buffer.which_chunk(63) != 1) throw std::runtime_error("which_chunk(63) should be 1");
}

void test_csv_buffer_which_chunk_boundary_64() {
    TempCSVFile temp_file(createTestCSV());
    CSVBuffer buffer(temp_file.filename());
    if (buffer.which_chunk(64) != 2) throw std::runtime_error("which_chunk(64) should be 2");
}

void test_csv_buffer_which_chunk_large_values() {
    TempCSVFile temp_file(createTestCSV());
    CSVBuffer buffer(temp_file.filename());
    if (buffer.which_chunk(1000) != 31) throw std::runtime_error("which_chunk(1000) should be 31");
    if (buffer.which_chunk(10000) != 312) throw std::runtime_error("which_chunk(10000) should be 312");
    if (buffer.which_chunk(100000) != 3125) throw std::runtime_error("which_chunk(100000) should be 3125");
}

void test_csv_buffer_reload_multiple_times() {
    TempCSVFile temp_file(createTestCSV());
    CSVBuffer buffer(temp_file.filename());
    
    for (int i = 0; i < 10; i++) {
        buffer.reload();
        if (buffer.which_chunk(i) != 0) throw std::runtime_error("Reload failed on iteration " + std::to_string(i));
    }
}

void test_csv_buffer_edge_case_max_size_t() {
    TempCSVFile temp_file(createTestCSV());
    CSVBuffer buffer(temp_file.filename());
    // Test with very large line number (but not overflow)
    size_t large_line = SIZE_MAX / 2;
    size_t expected_chunk = large_line / 32;
    if (buffer.which_chunk(large_line) != expected_chunk) {
        throw std::runtime_error("Large line number calculation failed");
    }
}

// ============================================================================
// CSVModel Tests - Expanded
// ============================================================================

void test_csv_model_constructor_default_state() {
    CSVModel model;
    if (model.is_open()) throw std::runtime_error("Model should not be open initially");
    if (model.delimiter() != ',') throw std::runtime_error("Default delimiter should be comma");
    if (model.RowCountKnown()) throw std::runtime_error("Row count should not be known initially");
}

void test_csv_model_open_valid_file() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    if (!model.Open(temp_file.filename())) throw std::runtime_error("Should open valid file");
    if (!model.is_open()) throw std::runtime_error("Model should be open after successful Open()");
    model.Close();
}

void test_csv_model_open_nonexistent_file() {
    CSVModel model;
    if (model.Open("/nonexistent/path/file.csv")) throw std::runtime_error("Should not open nonexistent file");
    if (model.is_open()) throw std::runtime_error("Model should not be open after failed Open()");
}

void test_csv_model_open_empty_file() {
    TempCSVFile temp_file("");
    CSVModel model;
    if (model.Open(temp_file.filename())) throw std::runtime_error("Should not open empty file");
    if (model.is_open()) throw std::runtime_error("Model should not be open after failed Open()");
}

void test_csv_model_open_file_with_only_header() {
    TempCSVFile temp_file("id,name,email\n");
    CSVModel model;
    if (!model.Open(temp_file.filename())) throw std::runtime_error("Should open file with only header");
    if (!model.is_open()) throw std::runtime_error("Model should be open");
    if (model.RowCount() != 0) throw std::runtime_error("Row count should be 0 for header-only file");
    model.Close();
}

void test_csv_model_open_file_with_only_header_no_newline() {
    TempCSVFile temp_file("id,name,email");
    CSVModel model;
    if (!model.Open(temp_file.filename())) throw std::runtime_error("Should open file with header but no newline");
    if (!model.is_open()) throw std::runtime_error("Model should be open");
    model.Close();
}

void test_csv_model_close_when_not_open() {
    CSVModel model;
    // Should not throw when closing a model that's not open
    model.Close();
    if (model.is_open()) throw std::runtime_error("Model should not be open after Close()");
}

void test_csv_model_close_multiple_times() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    model.Open(temp_file.filename());
    model.Close();
    model.Close();
    model.Close();
    if (model.is_open()) throw std::runtime_error("Model should not be open after multiple Close() calls");
}

void test_csv_model_get_header_normal_csv() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    model.Open(temp_file.filename());
    
    auto header = model.GetHeader();
    if (header.size() != 3) throw std::runtime_error("Header should have 3 columns");
    if (header[0] != "id") throw std::runtime_error("First column should be 'id'");
    if (header[1] != "name") throw std::runtime_error("Second column should be 'name'");
    if (header[2] != "email") throw std::runtime_error("Third column should be 'email'");
    
    model.Close();
}

void test_csv_model_get_header_single_column() {
    TempCSVFile temp_file("id\n1\n2\n3\n");
    CSVModel model;
    model.Open(temp_file.filename());
    
    auto header = model.GetHeader();
    if (header.size() != 1) throw std::runtime_error("Header should have 1 column");
    if (header[0] != "id") throw std::runtime_error("Single column should be 'id'");
    
    model.Close();
}

void test_csv_model_get_header_many_columns() {
    TempCSVFile temp_file("col1,col2,col3,col4,col5,col6,col7,col8,col9,col10\n1,2,3,4,5,6,7,8,9,10\n");
    CSVModel model;
    model.Open(temp_file.filename());
    
    auto header = model.GetHeader();
    if (header.size() != 10) throw std::runtime_error("Header should have 10 columns");
    
    model.Close();
}

void test_csv_model_get_header_empty_column_names() {
    TempCSVFile temp_file(",,,\n1,2,3\n");
    CSVModel model;
    model.Open(temp_file.filename());
    
    auto header = model.GetHeader();
    if (header.size() != 3) throw std::runtime_error("Header should have 3 columns even if empty");
    
    model.Close();
}

void test_csv_model_row_count_small_file() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    model.Open(temp_file.filename());
    
    if (model.RowCount() != 4) throw std::runtime_error("Small file should have 4 data rows");
    if (!model.RowCountKnown()) throw std::runtime_error("Row count should be known");
    
    model.Close();
}

void test_csv_model_row_count_single_row() {
    TempCSVFile temp_file("id,name\n1,Alice\n");
    CSVModel model;
    model.Open(temp_file.filename());
    
    if (model.RowCount() != 1) throw std::runtime_error("Single row file should have 1 data row");
    
    model.Close();
}

void test_csv_model_row_count_empty_file() {
    TempCSVFile temp_file("");
    CSVModel model;
    if (model.Open(temp_file.filename())) {
        if (model.RowCount() != 0) throw std::runtime_error("Empty file should have 0 rows");
        model.Close();
    }
}

void test_csv_model_row_count_header_only() {
    TempCSVFile temp_file("id,name,email\n");
    CSVModel model;
    model.Open(temp_file.filename());
    
    if (model.RowCount() != 0) throw std::runtime_error("Header-only file should have 0 data rows");
    
    model.Close();
}

void test_csv_model_delimiter_comma() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    model.Open(temp_file.filename());
    if (model.delimiter() != ',') throw std::runtime_error("Should detect comma delimiter");
    model.Close();
}

void test_csv_model_delimiter_tab() {
    TempCSVFile temp_file(createTestCSVWithDelimiter('\t'));
    CSVModel model;
    model.Open(temp_file.filename());
    if (model.delimiter() != '\t') throw std::runtime_error("Should detect tab delimiter");
    model.Close();
}

void test_csv_model_delimiter_semicolon() {
    TempCSVFile temp_file(createTestCSVWithDelimiter(';'));
    CSVModel model;
    model.Open(temp_file.filename());
    if (model.delimiter() != ';') throw std::runtime_error("Should detect semicolon delimiter");
    model.Close();
}

void test_csv_model_delimiter_pipe() {
    TempCSVFile temp_file(createTestCSVWithDelimiter('|'));
    CSVModel model;
    model.Open(temp_file.filename());
    if (model.delimiter() != '|') throw std::runtime_error("Should detect pipe delimiter");
    model.Close();
}

void test_csv_model_delimiter_mixed_content() {
    // Test with content that has multiple possible delimiters
    std::string content = "id,name,email\n1,Alice,Bob\n2,Charlie,David\n";
    TempCSVFile temp_file(content);
    CSVModel model;
    model.Open(temp_file.filename());
    if (model.delimiter() != ',') throw std::runtime_error("Should still detect comma as primary delimiter");
    model.Close();
}

void test_csv_model_find_next_exact_match() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    model.Open(temp_file.filename());
    
    auto result = model.FindNext("Alice", 0);
    if (!result.has_value()) throw std::runtime_error("Should find exact match 'Alice'");
    if (result->row != 0) throw std::runtime_error("Alice should be in row 0");
    if (result->col != 1) throw std::runtime_error("Alice should be in column 1");
    if (result->pos != 0) throw std::runtime_error("Alice should be at position 0");
    
    model.Close();
}

void test_csv_model_find_next_partial_match() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    model.Open(temp_file.filename());
    
    auto result = model.FindNext("lice", 0);
    if (!result.has_value()) throw std::runtime_error("Should find partial match 'lice' in 'Alice'");
    if (result->row != 0) throw std::runtime_error("Partial match should be in row 0");
    if (result->col != 1) throw std::runtime_error("Partial match should be in column 1");
    if (result->pos != 1) throw std::runtime_error("Partial match should be at position 1");
    
    model.Close();
}

void test_csv_model_find_next_not_found() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    model.Open(temp_file.filename());
    
    auto result = model.FindNext("NonexistentPattern", 0);
    if (result.has_value()) throw std::runtime_error("Should not find non-existent pattern");
    
    model.Close();
}

void test_csv_model_find_next_empty_pattern() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    model.Open(temp_file.filename());
    
    auto result = model.FindNext("", 0);
    if (result.has_value()) throw std::runtime_error("Should not find empty pattern");
    
    model.Close();
}

void test_csv_model_find_next_from_middle() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    model.Open(temp_file.filename());
    
    auto result = model.FindNext("Bob", 1); // Start from row 1
    if (!result.has_value()) throw std::runtime_error("Should find 'Bob' when starting from row 1");
    if (result->row != 1) throw std::runtime_error("Bob should be in row 1");
    
    model.Close();
}

void test_csv_model_find_next_beyond_end() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    model.Open(temp_file.filename());
    
    auto result = model.FindNext("Alice", 100); // Start beyond end
    if (result.has_value()) throw std::runtime_error("Should not find pattern when starting beyond end");
    
    model.Close();
}

void test_csv_model_find_prev_exact_match() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    model.Open(temp_file.filename());
    
    auto result = model.FindPrev("David", model.RowCount());
    if (!result.has_value()) throw std::runtime_error("Should find exact match 'David'");
    if (result->row != 3) throw std::runtime_error("David should be in last row");
    if (result->col != 1) throw std::runtime_error("David should be in column 1");
    
    model.Close();
}

void test_csv_model_find_prev_partial_match() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    model.Open(temp_file.filename());
    
    auto result = model.FindPrev("example", model.RowCount());
    if (!result.has_value()) throw std::runtime_error("Should find partial match 'example'");
    if (result->row != 3) throw std::runtime_error("Last 'example' should be in last row");
    if (result->col != 2) throw std::runtime_error("Match should be in email column");
    
    model.Close();
}

void test_csv_model_find_prev_not_found() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    model.Open(temp_file.filename());
    
    auto result = model.FindPrev("NonexistentPattern", model.RowCount());
    if (result.has_value()) throw std::runtime_error("Should not find non-existent pattern");
    
    model.Close();
}

void test_csv_model_find_prev_empty_pattern() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    model.Open(temp_file.filename());
    
    auto result = model.FindPrev("", model.RowCount());
    if (result.has_value()) throw std::runtime_error("Should not find empty pattern");
    
    model.Close();
}

void test_csv_model_find_prev_from_middle() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    model.Open(temp_file.filename());
    
    auto result = model.FindPrev("Alice", 2); // Start from row 2
    if (!result.has_value()) throw std::runtime_error("Should find 'Alice' when starting from row 2");
    if (result->row != 0) throw std::runtime_error("Alice should be in row 0");
    
    model.Close();
}

void test_csv_model_set_viewport_normal() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    model.Open(temp_file.filename());
    
    model.SetViewport(0, 2);
    auto visible_rows = model.GetVisibleRows();
    if (visible_rows.size() != 3) throw std::runtime_error("Viewport (0,2) should show header + 2 data rows");
    
    model.Close();
}

void test_csv_model_set_viewport_no_header() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    model.Open(temp_file.filename());
    
    model.SetViewport(1, 2);
    auto visible_rows = model.GetVisibleRows();
    if (visible_rows.size() != 2) throw std::runtime_error("Viewport (1,2) should show 2 data rows");
    
    model.Close();
}

void test_csv_model_set_viewport_large() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    model.Open(temp_file.filename());
    
    model.SetViewport(0, 100);
    auto visible_rows = model.GetVisibleRows();
    if (visible_rows.size() != 5) throw std::runtime_error("Large viewport should show all rows (header + 4 data)");
    
    model.Close();
}

void test_csv_model_set_viewport_beyond_end() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    model.Open(temp_file.filename());
    
    model.SetViewport(10, 100);
    auto visible_rows = model.GetVisibleRows();
    if (visible_rows.size() != 0) throw std::runtime_error("Viewport beyond end should show no rows");
    
    model.Close();
}

// ============================================================================
// Integration Tests - Expanded
// ============================================================================

void test_integration_full_workflow_basic() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    model.Open(temp_file.filename());
    
    if (model.RowCount() != 4) throw std::runtime_error("RowCount() should return 4");
    
    model.SetViewport(0, 2);
    auto visible_rows = model.GetVisibleRows();
    if (visible_rows.size() != 3) throw std::runtime_error("Visible rows should be 3");
    
    auto result = model.FindNext("Bob", 0);
    if (!result.has_value() || result->row != 1) throw std::runtime_error("FindNext should work correctly");
    
    model.Close();
}

void test_integration_navigation_and_viewport() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    model.Open(temp_file.filename());
    
    // Test various viewport settings
    model.SetViewport(0, 1);
    if (model.GetVisibleRows().size() != 2) throw std::runtime_error("Viewport (0,1) failed");
    
    model.SetViewport(1, 1);
    if (model.GetVisibleRows().size() != 1) throw std::runtime_error("Viewport (1,1) failed");
    
    model.SetViewport(0, 10);
    if (model.GetVisibleRows().size() != 5) throw std::runtime_error("Viewport (0,10) failed");
    
    model.Close();
}

void test_integration_search_and_navigation() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    model.Open(temp_file.filename());
    
    // Find all names
    auto alice = model.FindNext("Alice", 0);
    if (!alice.has_value() || alice->row != 0) throw std::runtime_error("Finding Alice failed");
    
    auto bob = model.FindNext("Bob", alice->row + 1);
    if (!bob.has_value() || bob->row != 1) throw std::runtime_error("Finding Bob failed");
    
    auto charlie = model.FindNext("Charlie", bob->row + 1);
    if (!charlie.has_value() || charlie->row != 2) throw std::runtime_error("Finding Charlie failed");
    
    auto david = model.FindNext("David", charlie->row + 1);
    if (!david.has_value() || david->row != 3) throw std::runtime_error("Finding David failed");
    
    // Find previous
    auto prev_david = model.FindPrev("David", model.RowCount());
    if (!prev_david.has_value() || prev_david->row != 3) throw std::runtime_error("Finding previous David failed");
    
    model.Close();
}

void test_integration_different_delimiters() {
    // Test comma
    TempCSVFile comma_file(createTestCSV());
    CSVModel comma_model;
    comma_model.Open(comma_file.filename());
    if (comma_model.delimiter() != ',') throw std::runtime_error("Comma delimiter failed");
    comma_model.Close();
    
    // Test tab
    TempCSVFile tab_file(createTestCSVWithDelimiter('\t'));
    CSVModel tab_model;
    tab_model.Open(tab_file.filename());
    if (tab_model.delimiter() != '\t') throw std::runtime_error("Tab delimiter failed");
    tab_model.Close();
    
    // Test semicolon
    TempCSVFile semicolon_file(createTestCSVWithDelimiter(';'));
    CSVModel semicolon_model;
    semicolon_model.Open(semicolon_file.filename());
    if (semicolon_model.delimiter() != ';') throw std::runtime_error("Semicolon delimiter failed");
    semicolon_model.Close();
}

void test_integration_large_file() {
    // Create a larger CSV file
    std::string large_csv = "id,name,email\n";
    for (int i = 1; i <= 100; ++i) {
        large_csv += std::to_string(i) + ",User" + std::to_string(i) + ",user" + std::to_string(i) + "@example.com\n";
    }
    TempCSVFile large_file(large_csv);
    
    CSVModel model;
    model.Open(large_file.filename());
    
    if (model.RowCount() != 100) throw std::runtime_error("Large file should have 100 rows");
    
    // Test finding in large file
    auto result = model.FindNext("User50", 0);
    if (!result.has_value() || result->row != 49) throw std::runtime_error("Finding in large file failed");
    
    // Test viewport with large file
    model.SetViewport(0, 10);
    auto visible_rows = model.GetVisibleRows();
    if (visible_rows.size() != 11) throw std::runtime_error("Large file viewport failed");
    
    model.Close();
}

void test_integration_edge_cases() {
    // Test empty file
    TempCSVFile empty_file("");
    CSVModel empty_model;
    if (empty_model.Open(empty_file.filename())) {
        empty_model.Close();
    }
    
    // Test header only
    TempCSVFile header_only("id,name,email\n");
    CSVModel header_model;
    header_model.Open(header_only.filename());
    if (header_model.RowCount() != 0) throw std::runtime_error("Header-only file should have 0 rows");
    header_model.Close();
    
    // Test single row
    TempCSVFile single_row("id,name\n1,Alice\n");
    CSVModel single_model;
    single_model.Open(single_row.filename());
    if (single_model.RowCount() != 1) throw std::runtime_error("Single row file should have 1 row");
    single_model.Close();
}

void test_integration_multiple_operations() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    model.Open(temp_file.filename());
    
    // Perform many operations in sequence
    for (int i = 0; i < 10; i++) {
        model.SetViewport(0, 2);
        model.GetVisibleRows();
        model.FindNext("Alice", 0);
        model.FindPrev("David", model.RowCount());
        model.RowCount();
        model.GetHeader();
    }
    
    model.Close();
}

void test_integration_stress_test() {
    // Create a file with many rows
    std::string stress_csv = "id,value\n";
    for (int i = 0; i < 1000; i++) {
        stress_csv += std::to_string(i) + ",test" + std::to_string(i) + "\n";
    }
    TempCSVFile stress_file(stress_csv);
    
    CSVModel model;
    model.Open(stress_file.filename());
    
    if (model.RowCount() != 1000) throw std::runtime_error("Stress test row count failed");
    
    // Perform many search operations
    for (int i = 0; i < 100; i++) {
        std::string pattern = "test" + std::to_string(i);
        auto result = model.FindNext(pattern, 0);
        if (!result.has_value() || result->row != i) {
            throw std::runtime_error("Stress test search failed for pattern " + pattern);
        }
    }
    
    model.Close();
}

int main() {
    std::cout << "Running CSVTUI Expanded Test Suite\n";
    std::cout << "====================================\n\n";
    
    ExpandedTestRunner runner;
    
    // CSVBuffer Tests
    std::cout << "CSVBuffer Tests:\n";
    runner.run_test("CSVBuffer_Constructor_Basic", test_csv_buffer_constructor_basic);
    runner.run_test("CSVBuffer_Constructor_EmptyFile", test_csv_buffer_constructor_empty_file);
    runner.run_test("CSVBuffer_Constructor_LargeFilename", test_csv_buffer_constructor_large_filename);
    runner.run_test("CSVBuffer_WhichChunk_Zero", test_csv_buffer_which_chunk_zero);
    runner.run_test("CSVBuffer_WhichChunk_Boundary31", test_csv_buffer_which_chunk_boundary_31);
    runner.run_test("CSVBuffer_WhichChunk_Boundary32", test_csv_buffer_which_chunk_boundary_32);
    runner.run_test("CSVBuffer_WhichChunk_Boundary63", test_csv_buffer_which_chunk_boundary_63);
    runner.run_test("CSVBuffer_WhichChunk_Boundary64", test_csv_buffer_which_chunk_boundary_64);
    runner.run_test("CSVBuffer_WhichChunk_LargeValues", test_csv_buffer_which_chunk_large_values);
    runner.run_test("CSVBuffer_Reload_MultipleTimes", test_csv_buffer_reload_multiple_times);
    runner.run_test("CSVBuffer_EdgeCase_MaxSizeT", test_csv_buffer_edge_case_max_size_t);
    
    std::cout << "\nCSVModel Tests:\n";
    runner.run_test("CSVModel_Constructor_DefaultState", test_csv_model_constructor_default_state);
    runner.run_test("CSVModel_Open_ValidFile", test_csv_model_open_valid_file);
    runner.run_test("CSVModel_Open_NonexistentFile", test_csv_model_open_nonexistent_file);
    runner.run_test("CSVModel_Open_EmptyFile", test_csv_model_open_empty_file);
    runner.run_test("CSVModel_Open_FileWithOnlyHeader", test_csv_model_open_file_with_only_header);
    runner.run_test("CSVModel_Open_FileWithOnlyHeaderNoNewline", test_csv_model_open_file_with_only_header_no_newline);
    runner.run_test("CSVModel_Close_WhenNotOpen", test_csv_model_close_when_not_open);
    runner.run_test("CSVModel_Close_MultipleTimes", test_csv_model_close_multiple_times);
    runner.run_test("CSVModel_GetHeader_NormalCSV", test_csv_model_get_header_normal_csv);
    runner.run_test("CSVModel_GetHeader_SingleColumn", test_csv_model_get_header_single_column);
    runner.run_test("CSVModel_GetHeader_ManyColumns", test_csv_model_get_header_many_columns);
    runner.run_test("CSVModel_GetHeader_EmptyColumnNames", test_csv_model_get_header_empty_column_names);
    runner.run_test("CSVModel_RowCount_SmallFile", test_csv_model_row_count_small_file);
    runner.run_test("CSVModel_RowCount_SingleRow", test_csv_model_row_count_single_row);
    runner.run_test("CSVModel_RowCount_EmptyFile", test_csv_model_row_count_empty_file);
    runner.run_test("CSVModel_RowCount_HeaderOnly", test_csv_model_row_count_header_only);
    runner.run_test("CSVModel_Delimiter_Comma", test_csv_model_delimiter_comma);
    runner.run_test("CSVModel_Delimiter_Tab", test_csv_model_delimiter_tab);
    runner.run_test("CSVModel_Delimiter_Semicolon", test_csv_model_delimiter_semicolon);
    runner.run_test("CSVModel_Delimiter_Pipe", test_csv_model_delimiter_pipe);
    runner.run_test("CSVModel_Delimiter_MixedContent", test_csv_model_delimiter_mixed_content);
    runner.run_test("CSVModel_FindNext_ExactMatch", test_csv_model_find_next_exact_match);
    runner.run_test("CSVModel_FindNext_PartialMatch", test_csv_model_find_next_partial_match);
    runner.run_test("CSVModel_FindNext_NotFound", test_csv_model_find_next_not_found);
    runner.run_test("CSVModel_FindNext_EmptyPattern", test_csv_model_find_next_empty_pattern);
    runner.run_test("CSVModel_FindNext_FromMiddle", test_csv_model_find_next_from_middle);
    runner.run_test("CSVModel_FindNext_BeyondEnd", test_csv_model_find_next_beyond_end);
    runner.run_test("CSVModel_FindPrev_ExactMatch", test_csv_model_find_prev_exact_match);
    runner.run_test("CSVModel_FindPrev_PartialMatch", test_csv_model_find_prev_partial_match);
    runner.run_test("CSVModel_FindPrev_NotFound", test_csv_model_find_prev_not_found);
    runner.run_test("CSVModel_FindPrev_EmptyPattern", test_csv_model_find_prev_empty_pattern);
    runner.run_test("CSVModel_FindPrev_FromMiddle", test_csv_model_find_prev_from_middle);
    runner.run_test("CSVModel_SetViewport_Normal", test_csv_model_set_viewport_normal);
    runner.run_test("CSVModel_SetViewport_NoHeader", test_csv_model_set_viewport_no_header);
    runner.run_test("CSVModel_SetViewport_Large", test_csv_model_set_viewport_large);
    runner.run_test("CSVModel_SetViewport_BeyondEnd", test_csv_model_set_viewport_beyond_end);
    
    std::cout << "\nIntegration Tests:\n";
    runner.run_test("Integration_FullWorkflow_Basic", test_integration_full_workflow_basic);
    runner.run_test("Integration_NavigationAndViewport", test_integration_navigation_and_viewport);
    runner.run_test("Integration_SearchAndNavigation", test_integration_search_and_navigation);
    runner.run_test("Integration_DifferentDelimiters", test_integration_different_delimiters);
    runner.run_test("Integration_LargeFile", test_integration_large_file);
    runner.run_test("Integration_EdgeCases", test_integration_edge_cases);
    runner.run_test("Integration_MultipleOperations", test_integration_multiple_operations);
    runner.run_test("Integration_StressTest", test_integration_stress_test);
    
    runner.print_summary();
    
    return runner.all_passed() ? 0 : 1;
}