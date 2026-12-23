// Persistence.h - saves and loads books as JSON.
#pragma once
#include <cstdio>
#include <fstream>
#include <limits>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include <nlohmann/json.hpp>
#include "LibraryManager.h"

using json = nlohmann::json;

inline json bookToJson(const Book& b) {
    return json{{"id", b.id}, {"title", b.title}, {"author", b.author},
                {"category", b.category}, {"studentName", b.studentName},
                {"studentId", b.studentId}, {"status", b.status}, {"seq", b.seq}};
}

inline bool fileExists(const std::string& path) { return std::ifstream(path).good(); }

// Write to a temporary file first, then swap it in. If the program stops half
// way, the previous data is still in the file or in its .bak copy.
inline bool writeFileSafely(const std::string& path, const std::string& text) {
    const std::string tmp = path + ".tmp", bak = path + ".bak";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        out << text;
        out.flush();
        if (!out) return false;
    }
    std::remove(bak.c_str());
    if (fileExists(path) && std::rename(path.c_str(), bak.c_str()) != 0) return false;
    if (std::rename(tmp.c_str(), path.c_str()) != 0) {
        std::rename(bak.c_str(), path.c_str());   // put the old file back
        return false;
    }
    return true;
}

inline bool saveBooks(const std::string& path, const LibraryManager& library) {
    json list = json::array();
    for (const Book& b : library.list(Structure::Array)) list.push_back(bookToJson(b));
    return writeFileSafely(path, list.dump(2));
}

inline long long readJsonInteger(const json& value, const std::string& field) {
    if (value.is_number_unsigned()) {
        const auto number = value.get<json::number_unsigned_t>();
        if (number > static_cast<json::number_unsigned_t>(
                         std::numeric_limits<long long>::max()))
            throw std::runtime_error(field + " is out of range");
        return static_cast<long long>(number);
    }
    if (!value.is_number_integer()) throw std::runtime_error(field + " must be an integer");
    return value.get<long long>();
}

inline std::vector<Book> readBooksFromFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("could not open " + path);
    json list = json::parse(in, nullptr, false);
    if (list.is_discarded()) throw std::runtime_error("invalid JSON in " + path);
    if (!list.is_array()) throw std::runtime_error(path + " must contain a JSON array");

    std::vector<Book> books;
    std::set<int> ids;
    for (const json& item : list) {
        if (!item.is_object() || !item.contains("id") || !item.contains("title") ||
            !item.contains("author") || !item.contains("category") ||
            !item.contains("status") || !item.contains("seq"))
            throw std::runtime_error("Book record is missing a required field in " + path);
        if (item.contains("studentName") != item.contains("studentId"))
            throw std::runtime_error("Book borrower data is incomplete in " + path);

        const long long id = readJsonInteger(item.at("id"), "Book ID");
        const long long seq = readJsonInteger(item.at("seq"), "Book sequence");
        if (id < 1 || id > 999999999)
            throw std::runtime_error("Book IDs must be 1 to 999999999");
        if (seq <= 0 || seq == std::numeric_limits<long long>::max())
            throw std::runtime_error("Book sequence numbers must be positive and in range");
        if (!ids.insert(static_cast<int>(id)).second)
            throw std::runtime_error("Duplicate Book ID in file: " + std::to_string(id));

        Book b;
        b.id = static_cast<int>(id);
        b.seq = seq;
        const char* fields[] = {"title", "author", "category", "status"};
        std::string* destinations[] = {&b.title, &b.author, &b.category, &b.status};
        for (int i = 0; i < 4; i++) {
            const json& value = item.at(fields[i]);
            if (!value.is_string())
                throw std::runtime_error(std::string("Book ") + fields[i] + " must be a string");
            *destinations[i] = value.get<std::string>();
            if (i < 3 && (destinations[i]->empty() || destinations[i]->size() > 200))
                throw std::runtime_error(std::string("Book ") + fields[i] +
                                         " must be 1 to 200 bytes");
        }
        if (b.status != "Available" && b.status != "Issued")
            throw std::runtime_error("Book status must be Available or Issued");
        if (item.contains("studentName")) {
            if (!item.at("studentName").is_string() || !item.at("studentId").is_string())
                throw std::runtime_error("Book borrower data must be strings");
            b.studentName = item.at("studentName").get<std::string>();
            b.studentId = item.at("studentId").get<std::string>();
            const bool hasName = !b.studentName.empty();
            const bool hasStudentId = !b.studentId.empty();
            if (hasName != hasStudentId || b.studentName.size() > 200 ||
                b.studentId.size() > 50 || (b.status == "Available" && hasName))
                throw std::runtime_error("Book borrower data is invalid");
        }
        books.push_back(std::move(b));
    }
    return books;
}

// Fills all three structures. Throws on a damaged file, so that it is never
// silently overwritten with an empty library.
inline void loadBooks(const std::string& path, LibraryManager& library) {
    const std::string backup = path + ".bak";
    if (!fileExists(path)) {
        if (!fileExists(backup)) return;
        for (const Book& book : readBooksFromFile(backup)) library.add(book);
        return;
    }

    std::vector<Book> books;
    try {
        books = readBooksFromFile(path);
    } catch (const std::runtime_error& primaryError) {
        if (!fileExists(backup)) throw;
        try {
            books = readBooksFromFile(backup);
        } catch (const std::runtime_error& backupError) {
            throw std::runtime_error("Could not load " + path + " (" + primaryError.what() +
                                     "); backup also failed (" + backupError.what() + ")");
        }
    }
    for (const Book& book : books) library.add(book);
}
