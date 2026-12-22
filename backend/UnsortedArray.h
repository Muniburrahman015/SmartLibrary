// UnsortedArray.h - dynamic array written by hand (no std::vector).
// Books are kept in no particular order, so searching must scan one by one.
#pragma once
#include <cstddef>
#include <utility>
#include "Book.h"

class UnsortedArray {
    Book* data;
    int count;
    int capacity;

    // Double the capacity. It happens rarely, so insert is O(1) amortized.
    void grow() {
        int newCapacity = capacity * 2;
        Book* bigger = new Book[newCapacity];
        for (int i = 0; i < count; i++) bigger[i] = std::move(data[i]);
        delete[] data;
        data = bigger;
        capacity = newCapacity;
    }

    int indexOf(int id) const {            // linear search: O(n)
        for (int i = 0; i < count; i++)
            if (data[i].id == id) return i;
        return -1;
    }

public:
    UnsortedArray() : data(new Book[8]), count(0), capacity(8) {}
    ~UnsortedArray() { delete[] data; }
    UnsortedArray(const UnsortedArray&) = delete;
    UnsortedArray& operator=(const UnsortedArray&) = delete;

    // Append at the end. The caller must make sure the ID is not already used
    // (LibraryManager does this), otherwise every insert would cost O(n).
    void insert(const Book& book) {
        if (count == capacity) grow();
        data[count++] = book;
    }

    Book* search(int id) {
        int i = indexOf(id);
        return i < 0 ? nullptr : &data[i];
    }

    // Find the book (O(n)), then move the last book into the gap (O(1)).
    bool remove(int id) {
        int i = indexOf(id);
        if (i < 0) return false;
        if (i != count - 1) data[i] = std::move(data[count - 1]);
        data[count - 1] = Book();
        count--;
        return true;
    }

    // Display / traversal: calls visit(book) for every book in array order.
    template <class Visit>
    void forEach(Visit visit) const {
        for (int i = 0; i < count; i++) visit(data[i]);
    }

    int size() const { return count; }
    int getCapacity() const { return capacity; }
    std::size_t memoryBytes() const { return sizeof(*this) + capacity * sizeof(Book); }
};
