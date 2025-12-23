#pragma once

#include <iostream>
#include <string>
#include <vector>
#include <functional>
#include <stdexcept>

class SimpleTestFramework {
public:
    struct TestResult {
        std::string test_name;
        bool passed;
        std::string message;
    };
    
    static SimpleTestFramework& instance() {
        static SimpleTestFramework instance;
        return instance;
    }
    
    void add_test(const std::string& test_name, std::function<void()> test_func) {
        tests_.push_back({test_name, test_func});
    }
    
    void run_all_tests() {
        int passed = 0;
        int failed = 0;
        
        std::cout << "Running " << tests_.size() << " tests...\n";
        
        for (const auto& test : tests_) {
            try {
                test.test_func();
                results_.push_back({test.test_name, true, ""});
                std::cout << "✓ " << test.test_name << " PASSED\n";
                passed++;
            } catch (const std::exception& e) {
                results_.push_back({test.test_name, false, e.what()});
                std::cout << "✗ " << test.test_name << " FAILED: " << e.what() << "\n";
                failed++;
            } catch (...) {
                results_.push_back({test.test_name, false, "Unknown error"});
                std::cout << "✗ " << test.test_name << " FAILED: Unknown error\n";
                failed++;
            }
        }
        
        std::cout << "\nTest results: " << passed << " passed, " << failed << " failed\n";
        
        if (failed > 0) {
            std::cout << "\nFailed tests:\n";
            for (const auto& result : results_) {
                if (!result.passed) {
                    std::cout << "  - " << result.test_name << ": " << result.message << "\n";
                }
            }
        }
    }
    
    const std::vector<TestResult>& get_results() const {
        return results_;
    }
    
    int get_passed_count() const {
        int count = 0;
        for (const auto& result : results_) {
            if (result.passed) count++;
        }
        return count;
    }
    
    int get_failed_count() const {
        int count = 0;
        for (const auto& result : results_) {
            if (!result.passed) count++;
        }
        return count;
    }
    
private:
    struct TestCase {
        std::string test_name;
        std::function<void()> test_func;
    };
    
    std::vector<TestCase> tests_;
    std::vector<TestResult> results_;
};

#define TEST(test_name) \
    void test_name(); \
    struct test_name##_registrar { \
        test_name##_registrar() { \
            SimpleTestFramework::instance().add_test(#test_name, test_name); \
        } \
    } test_name##_instance; \
    void test_name()

#define EXPECT_TRUE(condition) \
    if (!(condition)) { \
        throw std::runtime_error(std::string("Expected true, but got false at ") + __FILE__ + ":" + std::to_string(__LINE__));
    }

#define EXPECT_FALSE(condition) \
    if ((condition)) { \
        throw std::runtime_error(std::string("Expected false, but got true at ") + __FILE__ + ":" + std::to_string(__LINE__));
    }

#define EXPECT_EQ(expected, actual) \
    if ((expected) != (actual)) { \
        throw std::runtime_error(std::string("Expected ") + std::to_string(expected) + " but got " + std::to_string(actual) + " at " + __FILE__ + ":" + std::to_string(__LINE__));
    }

#define EXPECT_NE(expected, actual) \
    if ((expected) == (actual)) { \
        throw std::runtime_error(std::string("Expected not equal to ") + std::to_string(expected) + " but got equal value at " + __FILE__ + ":" + std::to_string(__LINE__));
    }

#define EXPECT_STREQ(expected, actual) \
    if (std::string(expected) != std::string(actual)) { \
        throw std::runtime_error(std::string("Expected string '") + expected + "' but got '" + actual + "' at " + __FILE__ + ":" + std::to_string(__LINE__));
    }

#define EXPECT_NO_THROW(statement) \
    try { \
        statement; \
    } catch (...) { \
        throw std::runtime_error(std::string("Expected no exception, but got one at ") + __FILE__ + ":" + std::to_string(__LINE__));
    }

#define RUN_ALL_TESTS() \
    SimpleTestFramework::instance().run_all_tests(); \
    return SimpleTestFramework::instance().get_failed_count() == 0 ? 0 : 1