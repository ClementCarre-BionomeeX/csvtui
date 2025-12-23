# CSVTUI Test Suite

This directory contains comprehensive tests for the CSVTUI application. The tests cover all major components including CSVBuffer, CSVModel, CSVController, and CSVView.

## Quick Start with Makefile

The easiest way to run all tests:

```bash
# Compile and run all test suites
make tests
make run_all
```

Or use the individual test suites:

```bash
# Simple test suite (11 tests)
make simple_tests
make run_simple

# Expanded test suite (50+ tests)  
make expanded_tests
make run_expanded

# Fuzzy test suite (stress testing)
make fuzzy_tests
make run_fuzzy
```

## Manual Compilation

If you prefer manual compilation:

```bash
# Simple test suite
g++ -std=c++20 -I. -Isrc test/simple_test_runner.cpp src/csv_buffer.cpp src/csv_model.cpp -o test/simple_tests
./test/simple_tests

# Expanded test suite
g++ -std=c++20 -I. -Isrc test/expanded_test_runner.cpp src/csv_buffer.cpp src/csv_model.cpp -o test/expanded_tests
./test/expanded_tests

# Fuzzy test suite
g++ -std=c++20 -I. -Isrc test/fuzzy_test_runner.cpp src/csv_buffer.cpp src/csv_model.cpp -o test/fuzzy_tests
./test/fuzzy_tests
```

This will run 11 comprehensive tests covering:
- CSVBuffer functionality (constructor, chunk calculation, reload)
- CSVModel functionality (file operations, header parsing, row counting, search)
- Integration tests (full workflow, navigation, viewport management)

## Test Results

When you run the tests, you should see output like:

```
Running CSVTUI Simple Tests
============================

✓ CSVBuffer_Constructor PASSED
✓ CSVBuffer_WhichChunk PASSED
✓ CSVBuffer_Reload PASSED
✓ CSVModel_Constructor PASSED
✓ CSVModel_OpenAndClose PASSED
✓ CSVModel_GetHeader PASSED
✓ CSVModel_RowCount PASSED
✓ CSVModel_FindNext PASSED
✓ CSVModel_FindPrev PASSED
✓ CSVModel_DelimiterDetection PASSED
✓ Integration_FullWorkflow PASSED

Test results: 11 passed, 0 failed
```

## Test Coverage

### Simple Test Suite (11 tests)
Provides basic coverage of core functionality:
- CSVBuffer: Constructor, chunk calculation, reload
- CSVModel: File operations, header parsing, row counting, basic search
- Integration: Full workflow, navigation, viewport management

### Expanded Test Suite (50+ tests)
Comprehensive coverage including:

**CSVBuffer Tests (11 tests)**
- Constructor variations (basic, empty file, large filename)
- Chunk calculation (boundary conditions: 0, 31, 32, 63, 64, large values)
- Reload functionality (multiple reloads, edge cases)
- Large line number handling (SIZE_MAX testing)

**CSVModel Tests (30+ tests)**
- Constructor and default state verification
- File operations (open valid/nonexistent/empty files, close operations)
- Header parsing (normal, single column, many columns, empty column names)
- Row counting (small files, single row, empty files, header-only files)
- Delimiter detection (comma, tab, semicolon, pipe, mixed content)
- Search functionality (exact/partial matches, not found cases, empty patterns)
- Viewport management (normal, no header, large, beyond end)
- Edge cases and boundary conditions

**Integration Tests (8 tests)**
- Full workflow testing
- Navigation and viewport integration
- Search and navigation workflows
- Different delimiter handling
- Large file handling (100+ rows)
- Edge cases (empty files, header-only, single row)
- Multiple operations sequencing
- Stress testing (1000 rows, 100 search operations)

### Fuzzy Test Suite (11 tests)
**Stress testing with random inputs:**

**CSVBuffer Fuzzy Tests (3 tests)**
- Random chunk calculations (100 iterations with random line numbers)
- Stress reload testing (1000 rapid reload operations)
- Edge case testing (SIZE_MAX, boundary conditions)

**CSVModel Fuzzy Tests (6 tests)**
- Random CSV file generation (20 files with random content)
- Malformed CSV handling (10 malformed files)
- Random search operations (50 random searches)
- Random viewport settings (50 random viewports)
- Large random files (5 files with 100-500 rows)
- Concurrent operations (100 random operations)

**Integration Fuzzy Tests (3 tests)**
- Random workflows (10 workflows with random operation sequences)
- Stress testing (500 operations on 1000-row file)
- Edge case stress (50 edge case scenarios)

## Files

### Simple Test Suite
- `simple_test_runner.cpp` - Basic test executable (11 tests)
- `simple_test_framework.h` - Lightweight test framework
- `test_helpers.h` - Helper functions for testing
- `simple_CMakeLists.txt` - CMake configuration (alternative build method)

### Expanded Test Suite
- `expanded_test_runner.cpp` - Comprehensive test executable (50+ tests)
- Covers extensive edge cases, boundary conditions, and stress testing

### Fuzzy Test Suite
- `fuzzy_test_runner.cpp` - Stress test executable (11 tests)
- Random input generation and robustness testing
- Malformed file handling and edge case stress testing

### Build System
- `Makefile` - Comprehensive build system in root directory
- Provides easy compilation and execution of all test suites

## Test Statistics

- **Total Tests**: 70+ tests across all suites
- **Simple Suite**: 11 basic tests
- **Expanded Suite**: 50+ comprehensive tests
- **Fuzzy Suite**: 11 stress tests
- **CSVBuffer Tests**: 14 tests total
- **CSVModel Tests**: 36+ tests total
- **Integration Tests**: 11 tests total
- **Edge Cases Covered**: 25+ boundary condition tests
- **Stress Tests**: Large file handling (100-1000 rows, 500+ operations)
- **Random Inputs**: 1000+ random operations across fuzzy tests

## Notes

- No external dependencies required for either test framework
- Tests use temporary files that are automatically cleaned up
- Simple suite runs in under 1 second
- Expanded suite runs in 2-3 seconds
- Both frameworks provide clear pass/fail output with detailed error messages
- Expanded suite includes stress testing for robustness verification

## Recommendations

- **Quick Testing**: Use `simple_test_runner.cpp` for fast feedback during development
- **Comprehensive Testing**: Use `expanded_test_runner.cpp` for full coverage and edge case testing
- **CI/CD**: Include both test suites in continuous integration for maximum coverage