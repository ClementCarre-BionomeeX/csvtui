# CSVTUI Makefile for easy test execution

# Default target
all: tests

# Test targets
tests: simple_tests expanded_tests fuzzy_tests keybinding_tests navigation_tests
	@echo "All test suites compiled successfully!"

simple_tests:
	@echo "Compiling simple test suite..."
	@g++ -std=c++20 -I. -Isrc test/simple_test_runner.cpp src/csv_buffer.cpp src/csv_model.cpp -o test/simple_tests
	@echo "✓ Simple tests compiled"

expanded_tests:
	@echo "Compiling expanded test suite..."
	@g++ -std=c++20 -I. -Isrc test/expanded_test_runner.cpp src/csv_buffer.cpp src/csv_model.cpp -o test/expanded_tests
	@echo "✓ Expanded tests compiled"

fuzzy_tests:
	@echo "Compiling fuzzy test suite..."
	@g++ -std=c++20 -I. -Isrc test/fuzzy_test_runner.cpp src/csv_buffer.cpp src/csv_model.cpp -o test/fuzzy_tests
	@echo "✓ Fuzzy tests compiled"

keybinding_tests:
	@echo "Compiling keybinding test suite..."
	@g++ -std=c++20 -I. -Isrc test/keybinding_test_simple.cpp src/csv_buffer.cpp src/csv_model.cpp -o test/keybinding_tests
	@echo "✓ Keybinding tests compiled"

navigation_tests:
	@echo "Compiling navigation keybinding test suite..."
	@g++ -std=c++20 -I. -Isrc test/navigation_test_simple.cpp src/csv_buffer.cpp src/csv_model.cpp -o test/navigation_tests
	@echo "✓ Navigation tests compiled"

# Run targets
run_simple:
	@echo "Running simple test suite..."
	@cd test && ./simple_tests

run_expanded:
	@echo "Running expanded test suite..."
	@cd test && ./expanded_tests

run_fuzzy:
	@echo "Running fuzzy test suite..."
	@cd test && ./fuzzy_tests

run_keybinding:
	@echo "Running keybinding test suite..."
	@cd test && ./keybinding_tests

run_navigation:
	@echo "Running navigation keybinding test suite..."
	@cd test && ./navigation_tests

run_all:
	@echo "Running all test suites..."
	@echo "\n=== SIMPLE TESTS ==="
	@cd test && ./simple_tests
	@echo "\n=== EXPANDED TESTS ==="
	@cd test && ./expanded_tests
	@echo "\n=== FUZZY TESTS ==="
	@cd test && ./fuzzy_tests
	@echo "\n=== KEYBINDING TESTS ==="
	@cd test && ./keybinding_tests
	@echo "\n=== NAVIGATION TESTS ==="
	@cd test && ./navigation_tests

# Clean target
clean:
	@echo "Cleaning test binaries..."
	@rm -f test/simple_tests test/expanded_tests test/fuzzy_tests test/keybinding_tests test/navigation_tests
	@echo "✓ Cleaned test binaries"

# Build the main application
build:
	@echo "Building main application..."
	@mkdir -p build
	@cd build && cmake .. && make
	@echo "✓ Main application built"

# Run the main application
run:
	@echo "Running main application..."
	@./build/csvtui test/test.csv

# Comprehensive test and build
full_test:
	@echo "Building and testing everything..."
	@make tests
	@make run_all
	@echo "\n🎉 All tests completed! 🎉"

# Help target
help:
	@echo "CSVTUI Makefile Help"
	@echo "===================="
	@echo ""
	@echo "Test Compilation:"
	@echo "  make tests          - Compile all test suites"
	@echo "  make simple_tests   - Compile simple test suite"
	@echo "  make expanded_tests - Compile expanded test suite"
	@echo "  make fuzzy_tests    - Compile fuzzy test suite"
	@echo ""
	@echo "Test Execution:"
	@echo "  make run_simple     - Run simple test suite"
	@echo "  make run_expanded   - Run expanded test suite"
	@echo "  make run_fuzzy      - Run fuzzy test suite"
	@echo "  make run_keybinding - Run keybinding test suite"
	@echo "  make run_navigation - Run navigation keybinding test suite"
	@echo "  make run_all        - Run all test suites"
	@echo ""
	@echo "Application:"
	@echo "  make build          - Build main application"
	@echo "  make run            - Run main application"
	@echo ""
	@echo "Other:"
	@echo "  make clean          - Clean test binaries"
	@echo "  make full_test      - Build and run all tests"
	@echo "  make help           - Show this help"
	@echo ""

.PHONY: all tests simple_tests expanded_tests fuzzy_tests keybinding_tests navigation_tests run_simple run_expanded run_fuzzy run_keybinding run_navigation run_all clean build run full_test help