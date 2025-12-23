#pragma once

#include <fstream>
#include <filesystem>
#include <string>
#include <cstdlib>
#include <unistd.h>
#include <cstdio>

// Helper function to create temporary CSV files for testing
class TempCSVFile {
public:
    TempCSVFile(const std::string& content) {
        // Create a temporary file using a safer method
        char template_name[] = "/tmp/csvtui_test_XXXXXX";
        int fd = mkstemp(template_name);
        if (fd == -1) {
            throw std::runtime_error("Failed to create temporary file");
        }
        
        filename_ = template_name;
        
        // Write content to the file
        FILE* file = fdopen(fd, "w");
        if (!file) {
            close(fd);
            throw std::runtime_error("Failed to open temporary file for writing");
        }
        
        fwrite(content.c_str(), 1, content.size(), file);
        fclose(file);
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