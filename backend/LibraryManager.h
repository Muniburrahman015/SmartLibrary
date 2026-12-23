// LibraryManager.h - keeps the three structures holding exactly the same books.
// Every change goes through this class, so they cannot drift apart.
#pragma once
#include <algorithm>
#include <chrono>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include "AVLTree.h"
#include "HashTable.h"
#include "UnsortedArray.h"

enum class Structure { Array, AVL, Hash };

// Converts the API text ("array", "avl", "hash") into the enum.
inline bool parseStructure(const std::string& text, Structure& out) {
    if (text == "array") { out = Structure::Array; return true; }
    if (text == "avl")   { out = Structure::AVL;   return true; }
    if (text == "hash")  { out = Structure::Hash;  return true; }
    return false;
}

class LibraryManager {
    UnsortedArray array;
    AVLTree tree;
    HashTable table;
    long long nextSeq = 1;

public:
    Book* find(int id, Structure s) {
        switch (s) {
            case Structure::Array: return array.search(id);
            case Structure::AVL:   return tree.search(id);
            default:               return table.search(id);
        }
    }

    // Insert into all three. Returns false if the ID already exists.
    bool add(Book book) {
        if (table.search(book.id)) return false;
        if (book.seq <= 0) book.seq = nextSeq;
        if (book.seq >= nextSeq) {
            if (book.seq == std::numeric_limits<long long>::max())
                throw std::overflow_error("Book sequence number is exhausted");
            nextSeq = book.seq + 1;
        }
        array.insert(book);
        tree.insert(book);
        table.insert(book);
        return true;
    }

    bool updateDetails(int id, const std::string& title, const std::string& author,
                       const std::string& category) {
        Book* a = array.search(id);
        Book* t = tree.search(id);
        Book* h = table.search(id);
        if (!a || !t || !h) return false;

        Book updated = *a;
        updated.title = title;
        updated.author = author;
        updated.category = category;
        Book arrayCopy = updated;
        Book treeCopy = updated;
        Book tableCopy = updated;
        *a = std::move(arrayCopy);
        *t = std::move(treeCopy);
        *h = std::move(tableCopy);
        return true;
    }

    bool remove(int id) {
        if (!table.search(id)) return false;
        array.remove(id);
        tree.remove(id);
        table.remove(id);
        return true;
    }

    bool setStatus(int id, const std::string& status, const std::string& studentName = "",
                   const std::string& studentId = "") {
        if (status != "Available" && status != "Issued") return false;
        Book* a = array.search(id);
        Book* t = tree.search(id);
        Book* h = table.search(id);
        if (!a || !t || !h) return false;
        const std::string name = status == "Issued" ? studentName : "";
        const std::string student = status == "Issued" ? studentId : "";
        for (Book* book : {a, t, h}) {
            book->status = status;
            book->studentName = name;
            book->studentId = student;
        }
        return true;
    }

    // All books, in the natural order of the chosen structure.
    std::vector<Book> list(Structure s) const {
        std::vector<Book> out;               // only used to return results
        auto collect = [&out](const Book& b) { out.push_back(b); };
        if (s == Structure::Array)    array.forEach(collect);
        else if (s == Structure::AVL) tree.forEach(collect);
        else                          table.forEach(collect);
        return out;
    }

    std::vector<Book> recent(std::size_t limit) const {
        std::vector<Book> all = list(Structure::Array);
        std::sort(all.begin(), all.end(),
                  [](const Book& a, const Book& b) { return a.seq > b.seq; });
        if (all.size() > limit) all.resize(limit);
        return all;
    }

    // Average time of one search, in nanoseconds. One search is too quick to
    // time reliably, so it is repeated 1000 times.
    double timeSearch(int id, Structure s) {
        const int repeats = 1000;
        volatile int sink = 0;               // stops the compiler removing the loop
        volatile int key = id;
        auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < repeats; i++) {
            Book* b = find(key, s);
            sink = b ? b->id : -1;
        }
        auto stop = std::chrono::steady_clock::now();
        (void)sink;
        return std::chrono::duration<double, std::nano>(stop - start).count() / repeats;
    }

    // Do all three structures hold identical records?
    bool inSync() {
        if (array.size() != tree.size() || array.size() != table.size() || !tree.isValid())
            return false;
        bool same = true;
        array.forEach([&](const Book& a) {
            Book* copies[2] = {tree.search(a.id), table.search(a.id)};
            for (Book* c : copies)
                if (!c || c->title != a.title || c->author != a.author ||
                    c->category != a.category || c->studentName != a.studentName ||
                    c->studentId != a.studentId || c->status != a.status || c->seq != a.seq)
                    same = false;
        });
        return same;
    }

    int size() const { return array.size(); }
    const UnsortedArray& arrayRef() const { return array; }
    const AVLTree& treeRef() const { return tree; }
    const HashTable& tableRef() const { return table; }
};
