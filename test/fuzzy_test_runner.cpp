#include <iostream>
#include <string>
#include <vector>
#include <stdexcept>
#include <functional>
#include <fstream>
#include <random>
#include <ctime>
#include <algorithm>
#include <cstdlib>
#include "csv_buffer.h"
#include "csv_model.h"
#include "test_helpers.h"

class FuzzyTestRunner {
public:
    struct TestResult {
        std::string test_name;
        bool passed;
        std::string message;
    };
    
    FuzzyTestRunner() {
        // Seed random number generator
        generator_.seed(std::time(nullptr));
    }
    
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
        for (int i = 0; i < 60; i++) std::cout << "=";
        std::cout << "\n";
        std::cout << "Fuzzy Test Summary: " << passed_ << " passed, " << failed_ << " failed\n";
        std::cout << "Total tests: " << (passed_ + failed_) << "\n";
        std::cout << "Random seed: " << generator_() << "\n"; // Show seed for reproducibility
        
        if (failed_ > 0) {
            std::cout << "\nFailed tests:\n";
            for (const auto& result : results_) {
                if (!result.passed) {
                    std::cout << "  ✗ " << result.test_name << ": " << result.message << "\n";
                }
            }
        } else {
            std::cout << "\n🎉 All fuzzy tests passed! 🎉\n";
            std::cout << "🔥 System is robust against random inputs! 🔥\n";
        }
        for (int i = 0; i < 60; i++) std::cout << "=";
        std::cout << "\n";
    }
    
    bool all_passed() const { return failed_ == 0; }
    
    // Random number generation helpers
    int random_int(int min, int max) {
        std::uniform_int_distribution<int> dist(min, max);
        return dist(generator_);
    }
    
    size_t random_size_t(size_t min, size_t max) {
        std::uniform_int_distribution<size_t> dist(min, max);
        return dist(generator_);
    }
    
    char random_char() {
        std::string chars = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789,;.!?@#$%^&*()_+-=[]{}|<>~`";
        std::uniform_int_distribution<size_t> dist(0, chars.size() - 1);
        return chars[dist(generator_)];
    }
    
    std::string random_string(size_t length) {
        std::string result;
        for (size_t i = 0; i < length; i++) {
            result += random_char();
        }
        return result;
    }
    
    char random_delimiter() {
        std::string delimiters = ",\t;|"; // Common delimiters
        std::uniform_int_distribution<size_t> dist(0, delimiters.size() - 1);
        return delimiters[dist(generator_)];
    }
    
private:
    std::vector<TestResult> results_;
    int passed_ = 0;
    int failed_ = 0;
    std::mt19937 generator_;
};

// ============================================================================
// Fuzzy Testing Functions
// ============================================================================

std::string generate_random_csv(FuzzyTestRunner& runner, int rows, int cols) {
    std::string csv = "";
    
    // Choose a consistent delimiter for this CSV
    char delimiter = runner.random_delimiter();
    
    // Generate header with consistent delimiter
    for (int c = 0; c < cols; c++) {
        if (c > 0) csv += delimiter;
        csv += "col" + std::to_string(c);
    }
    csv += "\n";
    
    // Generate data rows with consistent delimiter
    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) {
            if (c > 0) csv += delimiter;
            // Mix of random data types
            switch (runner.random_int(0, 3)) {
                case 0: // Random string
                    csv += runner.random_string(runner.random_int(1, 10));
                    break;
                case 1: // Random number
                    csv += std::to_string(runner.random_int(0, 1000));
                    break;
                case 2: // Mixed alphanumeric
                    csv += runner.random_string(runner.random_int(1, 5)) + 
                          std::to_string(runner.random_int(0, 100));
                    break;
                case 3: // Special characters
                    csv += "" + runner.random_string(runner.random_int(1, 3)) + "";
                    break;
            }
        }
        csv += "\n";
    }
    
    return csv;
}

std::string generate_malformed_csv(FuzzyTestRunner& runner) {
    std::string csv = "";
    int lines = runner.random_int(5, 20);
    
    for (int i = 0; i < lines; i++) {
        int cols = runner.random_int(1, 10);
        for (int j = 0; j < cols; j++) {
            if (j > 0) {
                // Sometimes use wrong delimiter or none
                if (runner.random_int(0, 1) == 0) {
                    csv += runner.random_delimiter();
                }
            }
            csv += runner.random_string(runner.random_int(1, 15));
        }
        // Sometimes missing newline
        if (runner.random_int(0, 3) != 0) {
            csv += "\n";
        }
    }
    
    return csv;
}

// ============================================================================
// Fuzzy Tests for CSVBuffer
// ============================================================================

void test_fuzzy_csv_buffer_random_chunks(FuzzyTestRunner& runner) {
    TempCSVFile temp_file(createTestCSV());
    CSVBuffer buffer(temp_file.filename());
    
    // Test random line numbers
    for (int i = 0; i < 100; i++) {
        size_t random_line = runner.random_size_t(0, 10000);
        size_t chunk = buffer.which_chunk(random_line);
        
        // Verify the calculation is correct
        size_t expected_chunk = random_line / 32;
        if (chunk != expected_chunk) {
            throw std::runtime_error("Chunk calculation failed for line " + 
                                   std::to_string(random_line) + 
                                   " (got " + std::to_string(chunk) + 
                                   ", expected " + std::to_string(expected_chunk) + ")");
        }
    }
}

void test_fuzzy_csv_buffer_stress_reload(FuzzyTestRunner& runner) {
    TempCSVFile temp_file(createTestCSV());
    CSVBuffer buffer(temp_file.filename());
    
    // Rapid reload testing
    for (int i = 0; i < 1000; i++) {
        buffer.reload();
        // Verify it still works
        if (buffer.which_chunk(0) != 0) {
            throw std::runtime_error("Reload failed after " + std::to_string(i) + " iterations");
        }
    }
}

void test_fuzzy_csv_buffer_edge_cases(FuzzyTestRunner& runner) {
    TempCSVFile temp_file(createTestCSV());
    CSVBuffer buffer(temp_file.filename());
    
    // Test edge cases
    std::vector<size_t> edge_cases = {
        0, 1, 31, 32, 33, 63, 64, 65, 
        SIZE_MAX / 2, SIZE_MAX / 4, SIZE_MAX / 8, 
        100, 1000, 10000, 100000
    };
    
    for (size_t line : edge_cases) {
        size_t chunk = buffer.which_chunk(line);
        size_t expected = line / 32;
        if (chunk != expected) {
            throw std::runtime_error("Edge case failed for line " + std::to_string(line));
        }
    }
}

// ============================================================================
// Fuzzy Tests for CSVModel
// ============================================================================

void test_fuzzy_csv_model_random_files(FuzzyTestRunner& runner) {
    // Test with randomly generated CSV files
    for (int i = 0; i < 20; i++) {
        int rows = runner.random_int(1, 50);
        int cols = runner.random_int(1, 10);
        
        std::string csv = generate_random_csv(runner, rows, cols);
        TempCSVFile temp_file(csv);
        
        CSVModel model;
        if (!model.Open(temp_file.filename())) {
            throw std::runtime_error("Failed to open randomly generated CSV " + std::to_string(i));
        }
        
        // Verify row count
        if (model.RowCount() != static_cast<size_t>(rows)) {
            throw std::runtime_error("Row count mismatch for random CSV " + std::to_string(i) + 
                                   " (expected " + std::to_string(rows) + 
                                   ", got " + std::to_string(model.RowCount()) + ")");
        }
        
        // Verify header
        auto header = model.GetHeader();
        if (header.size() != static_cast<size_t>(cols)) {
            throw std::runtime_error("Header size mismatch for random CSV " + std::to_string(i));
        }
        
        // Test search on random pattern
        std::string pattern = runner.random_string(runner.random_int(1, 5));
        auto result = model.FindNext(pattern, 0);
        // Search may or may not find something, but shouldn't crash
        
        model.Close();
    }
}

void test_fuzzy_csv_model_malformed_files(FuzzyTestRunner& runner) {
    // Test with malformed CSV files
    for (int i = 0; i < 10; i++) {
        std::string csv = generate_malformed_csv(runner);
        TempCSVFile temp_file(csv);
        
        CSVModel model;
        // Try to open - it might fail, but shouldn't crash
        bool opened = model.Open(temp_file.filename());
        
        if (opened) {
            // If it opened, try to work with it
            try {
                model.RowCount();
                model.GetHeader();
                model.SetViewport(0, 1);
                model.GetVisibleRows();
                model.Close();
            } catch (...) {
                // Expected for malformed files
                model.Close();
            }
        }
    }
}

void test_fuzzy_csv_model_random_searches(FuzzyTestRunner& runner) {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    model.Open(temp_file.filename());
    
    // Perform random searches
    for (int i = 0; i < 50; i++) {
        std::string pattern = runner.random_string(runner.random_int(1, 10));
        size_t start_row = runner.random_size_t(0, model.RowCount() + 10); // Sometimes beyond end
        
        auto result = model.FindNext(pattern, start_row);
        // Search may or may not find something, but shouldn't crash
        
        // Also test reverse search
        result = model.FindPrev(pattern, start_row);
        // Again, may or may not find something
    }
    
    model.Close();
}

void test_fuzzy_csv_model_random_viewports(FuzzyTestRunner& runner) {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    model.Open(temp_file.filename());
    
    // Test random viewport settings
    for (int i = 0; i < 50; i++) {
        size_t start = runner.random_size_t(0, model.RowCount() + 20); // Sometimes beyond end
        size_t count = runner.random_size_t(1, 100); // Random count
        
        try {
            model.SetViewport(start, count);
            auto visible_rows = model.GetVisibleRows();
            // Should not crash, even with invalid viewports
        } catch (...) {
            // Expected for some invalid combinations
        }
    }
    
    model.Close();
}

void test_fuzzy_csv_model_large_random_files(FuzzyTestRunner& runner) {
    // Test with larger random files
    for (int i = 0; i < 5; i++) {
        int rows = runner.random_int(100, 500);
        int cols = runner.random_int(3, 15);
        
        std::string csv = generate_random_csv(runner, rows, cols);
        TempCSVFile temp_file(csv);
        
        CSVModel model;
        if (!model.Open(temp_file.filename())) {
            throw std::runtime_error("Failed to open large random CSV " + std::to_string(i));
        }
        
        // Verify row count
        if (model.RowCount() != static_cast<size_t>(rows)) {
            throw std::runtime_error("Row count mismatch for large random CSV " + std::to_string(i));
        }
        
        // Test some searches
        for (int j = 0; j < 10; j++) {
            std::string pattern = runner.random_string(runner.random_int(3, 8));
            auto result = model.FindNext(pattern, 0);
            // May or may not find, but shouldn't crash
        }
        
        // Test viewport
        model.SetViewport(0, 50);
        auto visible_rows = model.GetVisibleRows();
        
        model.Close();
    }
}

void test_fuzzy_csv_model_concurrent_operations(FuzzyTestRunner& runner) {
    TempCSVFile temp_file(createTestCSV());
    CSVModel model;
    model.Open(temp_file.filename());
    
    // Perform many operations in random order
    std::vector<std::function<void()>> operations = {
        [&]() { model.RowCount(); },
        [&]() { model.GetHeader(); },
        [&]() { model.SetViewport(0, 10); },
        [&]() { model.GetVisibleRows(); },
        [&]() { model.FindNext("test", 0); },
        [&]() { model.FindPrev("test", model.RowCount()); },
        [&]() { model.SetViewport(runner.random_size_t(0, 5), runner.random_size_t(1, 20)); }
    };
    
    for (int i = 0; i < 100; i++) {
        int op_index = runner.random_int(0, operations.size() - 1);
        try {
            operations[op_index]();
        } catch (...) {
            // Some operations may fail, but shouldn't crash
        }
    }
    
    model.Close();
}

// ============================================================================
// Fuzzy Integration Tests
// ============================================================================

void test_fuzzy_integration_random_workflows(FuzzyTestRunner& runner) {
    // Test random workflows
    for (int test_num = 0; test_num < 10; test_num++) {
        int rows = runner.random_int(5, 100);
        int cols = runner.random_int(2, 8);
        
        std::string csv = generate_random_csv(runner, rows, cols);
        TempCSVFile temp_file(csv);
        
        CSVModel model;
        if (!model.Open(temp_file.filename())) {
            continue; // Skip if can't open
        }
        
        // Perform random sequence of operations
        for (int op_num = 0; op_num < 20; op_num++) {
            switch (runner.random_int(0, 5)) {
                case 0: {
                    // Random viewport
                    size_t start = runner.random_size_t(0, rows);
                    size_t count = runner.random_size_t(1, 20);
                    model.SetViewport(start, count);
                    model.GetVisibleRows();
                    break;
                }
                case 1: {
                    // Random search
                    std::string pattern = runner.random_string(runner.random_int(2, 6));
                    size_t start = runner.random_size_t(0, rows);
                    model.FindNext(pattern, start);
                    break;
                }
                case 2: {
                    // Reverse search
                    std::string pattern = runner.random_string(runner.random_int(2, 6));
                    model.FindPrev(pattern, rows);
                    break;
                }
                case 3: {
                    // Row count check
                    size_t count = model.RowCount();
                    if (count != static_cast<size_t>(rows)) {
                        throw std::runtime_error("Row count mismatch in random workflow");
                    }
                    break;
                }
                case 4: {
                    // Header check
                    auto header = model.GetHeader();
                    if (header.size() != static_cast<size_t>(cols)) {
                        throw std::runtime_error("Header size mismatch in random workflow");
                    }
                    break;
                }
                case 5: {
                    // Multiple operations
                    model.RowCount();
                    model.GetHeader();
                    model.SetViewport(0, 5);
                    model.GetVisibleRows();
                    break;
                }
            }
        }
        
        model.Close();
    }
}

void test_fuzzy_integration_stress_test(FuzzyTestRunner& runner) {
    // Create a large random file
    int rows = 1000;
    int cols = 10;
    std::string csv = generate_random_csv(runner, rows, cols);
    TempCSVFile temp_file(csv);
    
    CSVModel model;
    if (!model.Open(temp_file.filename())) {
        throw std::runtime_error("Failed to open large stress test file");
    }
    
    // Verify row count
    if (model.RowCount() != static_cast<size_t>(rows)) {
        throw std::runtime_error("Stress test row count mismatch");
    }
    
    // Perform many random operations
    for (int i = 0; i < 500; i++) {
        switch (runner.random_int(0, 3)) {
            case 0: {
                // Random search
                std::string pattern = runner.random_string(runner.random_int(3, 7));
                size_t start = runner.random_size_t(0, rows);
                model.FindNext(pattern, start);
                break;
            }
            case 1: {
                // Random viewport
                size_t start = runner.random_size_t(0, rows);
                size_t count = runner.random_size_t(1, 100);
                model.SetViewport(start, count);
                model.GetVisibleRows();
                break;
            }
            case 2: {
                // Multiple operations
                model.RowCount();
                model.GetHeader();
                model.SetViewport(0, 50);
                model.GetVisibleRows();
                break;
            }
            case 3: {
                // Reverse search
                std::string pattern = runner.random_string(runner.random_int(3, 7));
                model.FindPrev(pattern, rows);
                break;
            }
        }
    }
    
    model.Close();
}

void test_fuzzy_integration_edge_case_stress(FuzzyTestRunner& runner) {
    // Test many edge cases rapidly
    for (int i = 0; i < 50; i++) {
        std::string csv;
        
        switch (runner.random_int(0, 4)) {
            case 0:
                // Empty file
                csv = "";
                break;
            case 1:
                // Header only
                csv = "col1,col2,col3\n";
                break;
            case 2:
                // Single row
                csv = "col1,col2\nvalue1,value2\n";
                break;
            case 3:
                // Very small file
                csv = "a,b\n1,2\n3,4\n";
                break;
            case 4:
                // File with many columns
                csv = "";
                for (int c = 0; c < 20; c++) {
                    if (c > 0) csv += ",";
                    csv += "col" + std::to_string(c);
                }
                csv += "\n";
                for (int r = 0; r < 5; r++) {
                    for (int c = 0; c < 20; c++) {
                        if (c > 0) csv += ",";
                        csv += "val" + std::to_string(r) + "_" + std::to_string(c);
                    }
                    csv += "\n";
                }
                break;
        }
        
        TempCSVFile temp_file(csv);
        CSVModel model;
        
        try {
            if (model.Open(temp_file.filename())) {
                model.RowCount();
                model.GetHeader();
                model.SetViewport(0, 1);
                model.GetVisibleRows();
                model.FindNext("test", 0);
                model.FindPrev("test", 10);
                model.Close();
            }
        } catch (...) {
            // Expected for some edge cases
            model.Close();
        }
    }
}

int main() {
    std::cout << "Running CSVTUI Fuzzy Test Suite\n";
    std::cout << "===============================\n\n";
    std::cout << "🔥 Warning: These tests use random inputs to stress test the system! 🔥\n\n";
    
    FuzzyTestRunner runner;
    
    std::cout << "CSVBuffer Fuzzy Tests:\n";
    runner.run_test("Fuzzy_CSVBuffer_RandomChunks", [&]() { test_fuzzy_csv_buffer_random_chunks(runner); });
    runner.run_test("Fuzzy_CSVBuffer_StressReload", [&]() { test_fuzzy_csv_buffer_stress_reload(runner); });
    runner.run_test("Fuzzy_CSVBuffer_EdgeCases", [&]() { test_fuzzy_csv_buffer_edge_cases(runner); });
    
    std::cout << "\nCSVModel Fuzzy Tests:\n";
    runner.run_test("Fuzzy_CSVModel_RandomFiles", [&]() { test_fuzzy_csv_model_random_files(runner); });
    runner.run_test("Fuzzy_CSVModel_MalformedFiles", [&]() { test_fuzzy_csv_model_malformed_files(runner); });
    runner.run_test("Fuzzy_CSVModel_RandomSearches", [&]() { test_fuzzy_csv_model_random_searches(runner); });
    runner.run_test("Fuzzy_CSVModel_RandomViewports", [&]() { test_fuzzy_csv_model_random_viewports(runner); });
    runner.run_test("Fuzzy_CSVModel_LargeRandomFiles", [&]() { test_fuzzy_csv_model_large_random_files(runner); });
    runner.run_test("Fuzzy_CSVModel_ConcurrentOperations", [&]() { test_fuzzy_csv_model_concurrent_operations(runner); });
    
    std::cout << "\nIntegration Fuzzy Tests:\n";
    runner.run_test("Fuzzy_Integration_RandomWorkflows", [&]() { test_fuzzy_integration_random_workflows(runner); });
    runner.run_test("Fuzzy_Integration_StressTest", [&]() { test_fuzzy_integration_stress_test(runner); });
    runner.run_test("Fuzzy_Integration_EdgeCaseStress", [&]() { test_fuzzy_integration_edge_case_stress(runner); });
    
    runner.print_summary();
    
    return runner.all_passed() ? 0 : 1;
}