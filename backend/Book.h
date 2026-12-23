// Book.h - the record stored in all three data structures.
#pragma once
#include <string>

struct Book {
    int id = 0;                        // unique key used by every search
    std::string title;
    std::string author;
    std::string category;
    std::string studentName;
    std::string studentId;
    std::string status = "Available";  // "Available" or "Issued"
    long long seq = 0;                 // order of addition (for "Recent Books")
};
