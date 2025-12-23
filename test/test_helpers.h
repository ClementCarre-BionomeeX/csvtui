#pragma once

#include <fstream>
#include <filesystem>
#include <string>

// Helper function to create temporary CSV files for testing
class TempCSVFile {
public:
    TempCSVFile(const std::string& content) {
        // Create a temporary file
        filename_ = std::tmpnam(nullptr);
        std::ofstream file(filename_);
        file << content;
        file.close();
    }
    
    ~TempCSVFile() {
        if (!filename_.empty()) {
            std::remove(filename_.c_str());
        }
    }
    
    const std::string& filename() const { return filename_; }
    
private:
    std::string filename_;
};

// Helper function to create a simple test CSV content
inline std::string createTestCSV() {
    return "id,name,email\n"
           "1,Alice,alice@example.com\n"
           "2,Bob,bob@example.com\n"
           "3,Charlie,charlie@example.com\n"
           "4,David,david@example.com\n";
}

// Helper function to create a CSV with different delimiters
inline std::string createTestCSVWithDelimiter(char delimiter) {
    std::string content = "id" + std::string(1, delimiter) + "name" + std::string(1, delimiter) + "email\n";
    content += "1" + std::string(1, delimiter) + "Alice" + std::string(1, delimiter) + "alice@example.com\n";
    content += "2" + std::string(1, delimiter) + "Bob" + std::string(1, delimiter) + "bob@example.com\n";
    return content;
}