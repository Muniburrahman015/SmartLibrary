// main.cpp - HTTP server and REST API for the Smart Library Management System.
// Run from the project folder, then open http://localhost:8080
#ifndef NOMINMAX
#define NOMINMAX   // stops Windows headers breaking std::min / std::max
#endif
#include <httplib.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <system_error>

#include "Benchmark.h"
#include "LibraryManager.h"
#include "Persistence.h"

using httplib::Request;
using httplib::Response;

static void send(Response& res, int status, const json& body) {
    res.status = status;
    res.set_content(body.dump(), "application/json");
}

static void fail(Response& res, int status, const std::string& message) {
    send(res, status, json{{"error", message}});
}

// Text -> positive Book ID (at most 9 digits, so it always fits in an int).
static bool parseId(const std::string& text, int& id) {
    if (text.empty() || text.size() > 9) return false;
    for (char c : text)
        if (c < '0' || c > '9') return false;
    id = std::stoi(text);
    return id > 0;
}

static std::string trim(const std::string& s) {
    std::size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    std::size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

static bool isJsonContentType(const std::string& value) {
    std::string mediaType = trim(value.substr(0, value.find(';')));
    std::transform(mediaType.begin(), mediaType.end(), mediaType.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return mediaType == "application/json";
}

// Reads a JSON request body. Requiring the JSON content type also stops other
// websites from silently posting forms to this local server.
static bool readJson(const Request& req, Response& res, json& body) {
    if (!isJsonContentType(req.get_header_value("Content-Type"))) {
        fail(res, 415, "Content-Type must be application/json");
        return false;
    }
    body = json::parse(req.body, nullptr, false);
    if (body.is_discarded() || !body.is_object()) {
        fail(res, 400, "Request body must be a JSON object");
        return false;
    }
    return true;
}

static bool readText(const json& body, const char* key, std::string& out) {
    if (!body.contains(key) || !body.at(key).is_string()) return false;
    out = trim(body.at(key).get<std::string>());
    return !out.empty() && out.size() <= 200;
}

static bool readStructure(const Request& req, Response& res, Structure& s) {
    std::string name = req.has_param("structure") ? req.get_param_value("structure") : "avl";
    if (parseStructure(name, s)) return true;
    fail(res, 400, "structure must be array, avl or hash");
    return false;
}

static json statJson(const bench::Stat& s) {
    return json{{"medianUs", s.median}, {"minUs", s.min}, {"maxUs", s.max},
                {"stddevUs", s.stddev}, {"operations", s.operations}, {"perOpNs", s.perOpNs()}};
}

static json benchmarkJson(const std::vector<bench::SizeResult>& results) {
    const char* keys[3] = {"array", "avl", "hash"};
    json sizes = json::array();
    for (const auto& r : results) {
        json entry{{"records", r.records}};
        for (int i = 0; i < 3; i++)
            entry[keys[i]] = json{{"insert", statJson(r.s[i].insert)},
                                  {"search", statJson(r.s[i].search)},
                                  {"update", statJson(r.s[i].update)},
                                  {"delete", statJson(r.s[i].remove)},
                                  {"memoryBytes", r.s[i].memoryBytes}};
        sizes.push_back(entry);
    }
    json out{{"seed", bench::SEED}, {"trials", bench::TRIALS},
             {"sizes", sizes}, {"matrix", nullptr}};

    if (results.size() >= 2) {
        bench::Matrix m = bench::decide(results);
        json matrix = json::object();
        for (int i = 0; i < 3; i++) {
            json ratings = json::array();
            for (int c = 0; c < 5; c++) ratings.push_back(m.rating[i][c]);
            matrix[keys[i]] = json{{"ratings", ratings}, {"score", m.score[i]},
                                   {"timeRatio", m.timeRatio[i]},
                                   {"bytesPerRecord", m.bytesPerRecord[i]},
                                   {"growth", m.growth[i]}};
        }
        out["matrix"] = matrix;
    }
    return out;
}

int main(int argc, char** argv) {
    // Work whether started from the project folder or from backend/.
    std::string root = fileExists("frontend/index.html") ? "." : "..";
    if (!fileExists(root + "/frontend/index.html")) {
        std::cerr << "Cannot find the frontend folder. Run this from the SmartLibrary folder.\n";
        return 1;
    }
    const std::string dataFile = root + "/backend/books.json";
    const std::string resultFile = root + "/backend/benchmark_results.json";
    int port = 8080;
    if (argc > 1 && (!parseId(argv[1], port) || port > 65535)) {
        std::cerr << "Usage: smartlibrary [port]\n";
        return 1;
    }

    LibraryManager library;
    try {
        loadBooks(dataFile, library);
    } catch (const std::exception& e) {
        std::cerr << "Could not load " << dataFile << ": " << e.what() << "\n";
        return 1;
    }

    std::mutex libraryLock;     // the server answers requests on several threads
    std::mutex benchmarkLock;   // only one benchmark at a time
    std::mutex resultLock;      // protects the saved result file
    httplib::Server server;

    server.set_mount_point("/", root + "/frontend");

    server.Get("/api/stats", [&](const Request&, Response& res) {
        std::lock_guard<std::mutex> guard(libraryLock);
        int issued = 0;
        for (const Book& b : library.list(Structure::Array))
            if (b.status == "Issued") issued++;
        json recent = json::array();
        for (const Book& b : library.recent(5)) recent.push_back(bookToJson(b));
        const UnsortedArray& a = library.arrayRef();
        const AVLTree& t = library.treeRef();
        const HashTable& h = library.tableRef();
        send(res, 200, json{
            {"total", library.size()},
            {"available", library.size() - issued},
            {"issued", issued},
            {"recent", recent},
            {"inSync", library.inSync()},
            {"array", {{"size", a.size()}, {"capacity", a.getCapacity()}}},
            {"avl", {{"size", t.size()}, {"height", t.treeHeight()},
                     {"rootBalance", t.rootBalance()}}},
            {"hash", {{"size", h.size()}, {"buckets", h.getBucketCount()},
                      {"loadFactor", h.loadFactor()}, {"longestChain", h.longestChain()},
                      {"collisions", h.collisions()}}}});
    });

    server.Get("/api/books", [&](const Request& req, Response& res) {
        Structure s;
        if (!readStructure(req, res, s)) return;
        std::lock_guard<std::mutex> guard(libraryLock);
        json books = json::array();
        for (const Book& b : library.list(s)) books.push_back(bookToJson(b));
        send(res, 200, json{{"total", library.size()}, {"books", books}});
    });

    server.Get(R"(/api/books/(\d+))", [&](const Request& req, Response& res) {
        int id;
        Structure s;
        if (!parseId(req.matches[1], id)) return fail(res, 400, "Invalid Book ID");
        if (!readStructure(req, res, s)) return;
        std::lock_guard<std::mutex> guard(libraryLock);
        double nanos = library.timeSearch(id, s);
        Book* book = library.find(id, s);
        if (!book)
            return send(res, 404, json{{"error", "No book with ID " + std::to_string(id)},
                                       {"timeNs", nanos}});
        send(res, 200, json{{"book", bookToJson(*book)}, {"timeNs", nanos}});
    });

    server.Post("/api/books", [&](const Request& req, Response& res) {
        json body;
        if (!readJson(req, res, body)) return;
        Book b;
        if (!body.contains("id") || !body.at("id").is_number_integer())
            return fail(res, 400, "Book ID must be a whole number");
        long long id;
        if (body.at("id").is_number_unsigned()) {
            const auto unsignedId = body.at("id").get<json::number_unsigned_t>();
            if (unsignedId > 999999999ULL)
                return fail(res, 400, "Book ID must be 1 to 999999999");
            id = static_cast<long long>(unsignedId);
        } else {
            id = body.at("id").get<long long>();
        }
        if (id < 1 || id > 999999999) return fail(res, 400, "Book ID must be 1 to 999999999");
        b.id = static_cast<int>(id);
        if (!readText(body, "title", b.title) || !readText(body, "author", b.author) ||
            !readText(body, "category", b.category))
            return fail(res, 400, "Title, author and category are required (max 200 bytes each)");

        std::lock_guard<std::mutex> guard(libraryLock);
        if (!library.add(b)) return fail(res, 409, "Book ID " + std::to_string(id) + " already exists");
        if (!saveBooks(dataFile, library)) {
            library.remove(b.id);                      // undo, so memory matches disk
            return fail(res, 500, "Could not save books.json");
        }
        send(res, 201, json{{"message", "Book added"},
                            {"book", bookToJson(*library.find(b.id, Structure::Hash))}});
    });

    server.Put(R"(/api/books/(\d+))", [&](const Request& req, Response& res) {
        int id;
        json body;
        if (!parseId(req.matches[1], id)) return fail(res, 400, "Invalid Book ID");
        if (!readJson(req, res, body)) return;
        std::string title, author, category;
        if (!readText(body, "title", title) || !readText(body, "author", author) ||
            !readText(body, "category", category))
            return fail(res, 400, "Title, author and category are required (max 200 bytes each)");

        std::lock_guard<std::mutex> guard(libraryLock);
        Book* found = library.find(id, Structure::Hash);
        if (!found) return fail(res, 404, "No book with that ID");
        Book backup = *found;
        if (!library.updateDetails(id, title, author, category))
            return fail(res, 500, "Could not update all book records");
        if (!saveBooks(dataFile, library)) {
            library.updateDetails(id, backup.title, backup.author, backup.category);
            return fail(res, 500, "Could not save books.json");
        }
        send(res, 200, json{{"message", "Book details updated"},
                            {"book", bookToJson(*library.find(id, Structure::Hash))}});
    });

    server.Put(R"(/api/books/(\d+)/status)", [&](const Request& req, Response& res) {
        int id;
        json body;
        std::string status;
        std::string studentName, studentId;
        if (!parseId(req.matches[1], id)) return fail(res, 400, "Invalid Book ID");
        if (!readJson(req, res, body)) return;
        if (!readText(body, "status", status) || (status != "Available" && status != "Issued"))
            return fail(res, 400, "status must be Available or Issued");
        if (status == "Issued") {
            if (!readText(body, "studentName", studentName) ||
                !readText(body, "studentId", studentId) || studentId.size() > 50)
                return fail(res, 400, "A student name and ID (max 50 characters) are required to issue a book");
        }

        std::lock_guard<std::mutex> guard(libraryLock);
        Book* book = library.find(id, Structure::Hash);
        if (!book) return fail(res, 404, "No book with that ID");
        if (book->status == status)
            return fail(res, 409, "Book is already " + status);
        const std::string old = book->status;
        const std::string oldStudentName = book->studentName;
        const std::string oldStudentId = book->studentId;
        if (!library.setStatus(id, status, studentName, studentId))
            return fail(res, 500, "Could not update all book records");
        if (!saveBooks(dataFile, library)) {
            library.setStatus(id, old, oldStudentName, oldStudentId);
            return fail(res, 500, "Could not save books.json");
        }
        send(res, 200, json{{"message", "Status updated"}});
    });

    server.Delete(R"(/api/books/(\d+))", [&](const Request& req, Response& res) {
        int id;
        if (!parseId(req.matches[1], id)) return fail(res, 400, "Invalid Book ID");
        std::lock_guard<std::mutex> guard(libraryLock);
        Book* found = library.find(id, Structure::Hash);
        if (!found) return fail(res, 404, "No book with ID " + std::to_string(id));
        Book backup = *found;
        library.remove(id);
        if (!saveBooks(dataFile, library)) {
            library.add(backup);
            return fail(res, 500, "Could not save books.json");
        }
        send(res, 200, json{{"message", "Book " + std::to_string(id) + " deleted"}});
    });

    server.Post("/api/benchmark", [&](const Request& req, Response& res) {
        json body;
        if (!readJson(req, res, body)) return;
        std::vector<int> sizes;
        if (body.contains("sizes") && body.at("sizes").is_array())
            for (const json& v : body.at("sizes")) {
                long long n = 0;
                if (v.is_number_unsigned()) {
                    const auto unsignedSize = v.get<json::number_unsigned_t>();
                    if (unsignedSize > 100000ULL)
                        return fail(res, 400, "Allowed sizes: 100, 1000, 10000, 100000");
                    n = static_cast<long long>(unsignedSize);
                } else if (v.is_number_integer()) {
                    n = v.get<long long>();
                }
                if (n != 100 && n != 1000 && n != 10000 && n != 100000)
                    return fail(res, 400, "Allowed sizes: 100, 1000, 10000, 100000");
                sizes.push_back(static_cast<int>(n));
            }
        std::sort(sizes.begin(), sizes.end());
        sizes.erase(std::unique(sizes.begin(), sizes.end()), sizes.end());
        if (sizes.size() < 2) return fail(res, 400, "Choose at least two sizes");

        std::unique_lock<std::mutex> running(benchmarkLock, std::try_to_lock);
        if (!running.owns_lock()) return fail(res, 409, "A benchmark is already running");
        try {
            std::vector<bench::SizeResult> results;
            for (int n : sizes) {
                std::cout << "Benchmarking " << n << " records..." << std::endl;
                results.push_back(bench::run(n));
            }
            json out = benchmarkJson(results);
            std::lock_guard<std::mutex> guard(resultLock);
            out["saved"] = writeFileSafely(resultFile, out.dump(2));
            send(res, 200, out);
        } catch (const std::exception& e) {
            fail(res, 500, e.what());
        }
    });

    server.Get("/api/benchmark/results", [&](const Request&, Response& res) {
        std::lock_guard<std::mutex> guard(resultLock);
        std::error_code ec;
        const bool exists = std::filesystem::exists(resultFile, ec);
        if (ec) return fail(res, 500, "Could not check benchmark results file");
        if (!exists) return fail(res, 404, "No benchmark has been run yet");

        std::ifstream in(resultFile, std::ios::binary);
        if (!in) return fail(res, 500, "Could not read benchmark results file");
        json saved = json::parse(in, nullptr, false);
        if (saved.is_discarded() || !saved.is_object() ||
            !saved.contains("sizes") || !saved.at("sizes").is_array() ||
            !saved.contains("matrix") || !saved.at("matrix").is_object())
            return fail(res, 500, "Benchmark results file is invalid");
        send(res, 200, saved);
    });

    std::cout << "Loaded " << library.size() << " books.\n"
              << "Open http://localhost:" << port << "  (press Ctrl+C to stop)" << std::endl;
    if (!server.listen("127.0.0.1", port)) {
        std::cerr << "Could not listen on port " << port << ". Is it already in use?\n";
        return 1;
    }
    return 0;
}
