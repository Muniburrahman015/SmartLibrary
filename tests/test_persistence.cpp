#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include "Persistence.h"

#define CHECK(c) do { if (!(c)) { std::cerr << "FAILED line " << __LINE__ << ": " #c "\n"; return false; } } while (0)

static bool runTests(const std::string& path) {
    LibraryManager source;
    Book first;
    first.id = 41;
    first.title = "First";
    first.author = "Author";
    first.category = "Category";
    CHECK(source.add(first));
    CHECK(source.setStatus(41, "Issued", "Student One", "S-41"));
    CHECK(saveBooks(path, source));

    LibraryManager restored;
    loadBooks(path, restored);
    CHECK(restored.size() == 1 && restored.inSync());
    Book* restoredFirst = restored.find(41, Structure::AVL);
    CHECK(restoredFirst->title == "First");
    CHECK(restoredFirst->status == "Issued");
    CHECK(restoredFirst->studentName == "Student One" && restoredFirst->studentId == "S-41");

    CHECK(source.setStatus(41, "Available"));
    CHECK(saveBooks(path, source));
    LibraryManager returned;
    loadBooks(path, returned);
    Book* returnedFirst = returned.find(41, Structure::Hash);
    CHECK(returnedFirst->status == "Available");
    CHECK(returnedFirst->studentName.empty() && returnedFirst->studentId.empty());

    Book second;
    second.id = 42;
    second.title = "Second";
    second.author = "Author";
    second.category = "Category";
    CHECK(source.add(second));
    CHECK(saveBooks(path, source));
    LibraryManager updated;
    loadBooks(path, updated);
    CHECK(updated.size() == 2 && updated.inSync());
    CHECK(updated.find(42, Structure::AVL)->title == "Second");

    {
        std::ofstream corrupt(path, std::ios::binary | std::ios::trunc);
        corrupt << "{invalid json";
    }
    LibraryManager recovered;
    loadBooks(path, recovered);
    CHECK(recovered.size() == 1 && recovered.find(41, Structure::Hash));
    CHECK(recovered.inSync());

    std::remove(path.c_str());
    LibraryManager backupOnly;
    loadBooks(path, backupOnly);
    CHECK(backupOnly.size() == 1 && backupOnly.find(41, Structure::Array));
    CHECK(backupOnly.inSync());

    std::remove((path + ".bak").c_str());
    {
        std::ofstream corrupt(path, std::ios::binary | std::ios::trunc);
        corrupt << "{invalid json";
    }
    LibraryManager invalid;
    bool rejectedCorruptFile = false;
    try { loadBooks(path, invalid); }
    catch (const std::runtime_error&) { rejectedCorruptFile = true; }
    CHECK(rejectedCorruptFile);
    return true;
}

int main() {
    const auto stamp = std::chrono::high_resolution_clock::now().time_since_epoch().count();
    const std::string path =
        (std::filesystem::temp_directory_path() /
         ("smartlibrary_persistence_" + std::to_string(stamp) + ".json")).string();
    const bool passed = runTests(path);
    std::remove(path.c_str());
    std::remove((path + ".tmp").c_str());
    std::remove((path + ".bak").c_str());
    if (!passed) return 1;
    std::cout << "Persistence tests passed.\n";
    return 0;
}
