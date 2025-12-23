#include <iostream>
#include <string>
#include <vector>
#include <stdexcept>
#include <functional>
#include "csv_buffer.h"
#include "csv_model.h"
#include "test_helpers.h"

class SimpleTestRunner {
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
        std::cout << "\nTest results: " << passed_ << " passed, " << failed_ << " failed\n";
        
        if (failed_ > 0) {
            std::cout << "\nFailed tests:\n";
            for (const auto& result : results_) {
                if (!result.passed) {
                    std::cout << "  - " << result.test_name << ": " << result.message << "\n";
                }
            }
        }
    }
    
    bool all_passed() const { return failed_ == 0; }
    
private:
    std::vector<TestResult> results_;
    int passed_ = 0;
    int failed_ = 0;
};

void test_csv_buffer_constructor() {
    TempCSVFile temp_file(createTestCSV());
    CSVBuffer buffer(temp_file.filename());
    // Just test that constructor doesn't throw and creates a valid object
    if (buffer.which_chunk(0) != 0) {
        throw std::runtime_error("Constructor should initialize properly");
    }
}

void test_csv_buffer_which_chunk() {
    TempCSVFile temp_file(createTestCSV());
    CSVBuffer buffer(temp_file.filename());
    
    if (buffer.which_chunk(0) != 0) throw std::runtime_error("which_chunk(0) failed");
    if (buffer.which_chunk(31) != 0) throw std::runtime_error("which_chunk(31) failed");
    if (buffer.which_chunk(32) != 1) throw std::runtime_error("which_chunk(32) failed");
    if (buffer.which_chunk(63) != 1) throw std::runtime_error("which_chunk(63) failed");
}

void test_csv_buffer_reload() {
    TempCSVFile temp_file(createTestCSV());
    CSVBuffer buffer(temp_file.filename());
    
    // Test that reload doesn't throw
    buffer.reload();
    
    // Test that which_chunk still works after reload
    if (buffer.which_chunk(10) != 0) throw std::runtime_error("reload() should maintain functionality");
}

void test_csv_model_constructor() {
    CSVModel model;
    if (model.is_open()) throw std::runtime_error("Model should not be open initially");
    if (model.delimiter() != ',') throw std::runtime_error("Default delimiter should be comma");
}

void test_csv_model_open_and_close() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    
    if (!model.Open(temp_file.filename())) throw std::runtime_error("Open() failed");
    if (!model.is_open()) throw std::runtime_error("Model should be open after Open()");
    
    model.Close();
    if (model.is_open()) throw std::runtime_error("Model should not be open after Close()");
}

void test_csv_model_get_header() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    if (!model.Open(temp_file.filename())) throw std::runtime_error("Open() failed");
    
    auto header = model.GetHeader();
    if (header.size() != 3) throw std::runtime_error("Header should have 3 columns");
    if (header[0] != "id") throw std::runtime_error("First header column should be 'id'");
    if (header[1] != "name") throw std::runtime_error("Second header column should be 'name'");
    if (header[2] != "email") throw std::runtime_error("Third header column should be 'email'");
    
    model.Close();
}

void test_csv_model_row_count() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    if (!model.Open(temp_file.filename())) throw std::runtime_error("Open() failed");
    
    if (model.RowCount() != 4) throw std::runtime_error("RowCount() should return 4 (data rows only)");
    if (!model.RowCountKnown()) throw std::runtime_error("RowCountKnown() should return true");
    
    model.Close();
}

void test_csv_model_find_next() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    if (!model.Open(temp_file.filename())) throw std::runtime_error("Open() failed");
    
    auto result = model.FindNext("Alice", 0);
    if (!result.has_value()) throw std::runtime_error("FindNext('Alice') should find a result");
    if (result->row != 0) throw std::runtime_error("Alice should be in row 0 (first data row)");
    if (result->col != 1) throw std::runtime_error("Alice should be in column 1");
    
    result = model.FindNext("Nonexistent", 0);
    if (result.has_value()) throw std::runtime_error("FindNext('Nonexistent') should not find a result");
    
    model.Close();
}

void test_csv_model_find_prev() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    if (!model.Open(temp_file.filename())) throw std::runtime_error("Open() failed");
    
    auto result = model.FindPrev("example.com", model.RowCount());
    if (!result.has_value()) throw std::runtime_error("FindPrev('example.com') should find a result");
    if (result->row != 3) throw std::runtime_error("Last example.com should be in row 3 (last data row)");
    
    result = model.FindPrev("Nonexistent", model.RowCount());
    if (result.has_value()) throw std::runtime_error("FindPrev('Nonexistent') should not find a result");
    
    model.Close();
}

void test_csv_model_delimiter_detection() {
    // Test comma delimiter
    TempCSVFile comma_file(createTestCSV());
    CSVModel comma_model;
    if (!comma_model.Open(comma_file.filename())) throw std::runtime_error("Open comma file failed");
    if (comma_model.delimiter() != ',') throw std::runtime_error("Comma delimiter not detected");
    comma_model.Close();
    
    // Test tab delimiter
    TempCSVFile tab_file(createTestCSVWithDelimiter('\t'));
    CSVModel tab_model;
    if (!tab_model.Open(tab_file.filename())) throw std::runtime_error("Open tab file failed");
    if (tab_model.delimiter() != '\t') throw std::runtime_error("Tab delimiter not detected");
    tab_model.Close();
}

void test_integration_full_workflow() {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    if (!model.Open(temp_file.filename())) throw std::runtime_error("Open() failed");
    
    // Test basic functionality
    if (model.RowCount() != 4) throw std::runtime_error("RowCount() should return 4 (data rows only)");
    
    // Test viewport - should include header + 2 data rows
    model.SetViewport(0, 2);
    auto visible_rows = model.GetVisibleRows();
    if (visible_rows.size() != 3) throw std::runtime_error("Visible rows should be 3 (header + 2 data rows)");
    
    // Test search
    auto result = model.FindNext("Bob", 0);
    if (!result.has_value()) throw std::runtime_error("FindNext('Bob') should find a result");
    if (result->row != 1) throw std::runtime_error("Bob should be in row 1 (second data row)");
    
    model.Close();
}

int main() {
    std::cout << "Running CSVTUI Simple Tests\n";
    std::cout << "============================\n\n";
    
    SimpleTestRunner runner;
    
    // CSVBuffer tests
    runner.run_test("CSVBuffer_Constructor", test_csv_buffer_constructor);
    runner.run_test("CSVBuffer_WhichChunk", test_csv_buffer_which_chunk);
    runner.run_test("CSVBuffer_Reload", test_csv_buffer_reload);
    
    // CSVModel tests
    runner.run_test("CSVModel_Constructor", test_csv_model_constructor);
    runner.run_test("CSVModel_OpenAndClose", test_csv_model_open_and_close);
    runner.run_test("CSVModel_GetHeader", test_csv_model_get_header);
    runner.run_test("CSVModel_RowCount", test_csv_model_row_count);
    runner.run_test("CSVModel_FindNext", test_csv_model_find_next);
    runner.run_test("CSVModel_FindPrev", test_csv_model_find_prev);
    runner.run_test("CSVModel_DelimiterDetection", test_csv_model_delimiter_detection);
    
    // Integration tests
    runner.run_test("Integration_FullWorkflow", test_integration_full_workflow);
    
    runner.print_summary();
    
    return runner.all_passed() ? 0 : 1;
}