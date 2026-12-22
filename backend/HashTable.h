// HashTable.h - hash table with separate chaining (a linked list per bucket).
#pragma once
#include <cstddef>
#include "Book.h"

class HashTable {
    struct Node {
        Book book;
        Node* next;
    };

    Node** buckets;       // array of linked-list heads
    int bucketCount;      // always a prime number
    int count;

    // Division method: a prime table size spreads patterned IDs more evenly.
    int hashFunction(int id) const {
        return static_cast<int>(static_cast<unsigned>(id) % static_cast<unsigned>(bucketCount));
    }

    static bool isPrime(int n) {
        if (n < 2) return false;
        for (int d = 2; d <= n / d; d++)
            if (n % d == 0) return false;
        return true;
    }

    static int nextPrime(int n) {
        while (!isPrime(n)) n++;
        return n;
    }

    // Grow to about twice the size and move every node to its new bucket: O(n).
    void rehash() {
        Node** oldBuckets = buckets;
        int oldCount = bucketCount;
        bucketCount = nextPrime(bucketCount * 2);
        buckets = new Node*[bucketCount]();
        for (int i = 0; i < oldCount; i++) {
            Node* n = oldBuckets[i];
            while (n) {
                Node* next = n->next;
                int b = hashFunction(n->book.id);
                n->next = buckets[b];
                buckets[b] = n;
                n = next;
            }
        }
        delete[] oldBuckets;
    }

public:
    static constexpr double MAX_LOAD = 0.75;

    HashTable() : buckets(new Node*[11]()), bucketCount(11), count(0) {}
    ~HashTable() {
        for (int i = 0; i < bucketCount; i++) {
            Node* n = buckets[i];
            while (n) {
                Node* next = n->next;
                delete n;
                n = next;
            }
        }
        delete[] buckets;
    }
    HashTable(const HashTable&) = delete;
    HashTable& operator=(const HashTable&) = delete;

    void insert(const Book& book) {
        if (search(book.id)) return;                       // duplicate ID: ignore
        if (count + 1 > bucketCount * MAX_LOAD) rehash();
        int b = hashFunction(book.id);
        buckets[b] = new Node{book, buckets[b]};           // add at head of chain
        count++;
    }

    Book* search(int id) {
        for (Node* n = buckets[hashFunction(id)]; n; n = n->next)
            if (n->book.id == id) return &n->book;
        return nullptr;
    }

    bool remove(int id) {
        Node** link = &buckets[hashFunction(id)];          // pointer to the link we may change
        while (*link) {
            if ((*link)->book.id == id) {
                Node* dead = *link;
                *link = dead->next;
                delete dead;
                count--;
                return true;
            }
            link = &(*link)->next;
        }
        return false;
    }

    // Display / traversal: bucket by bucket (not sorted).
    template <class Visit>
    void forEach(Visit visit) const {
        for (int i = 0; i < bucketCount; i++)
            for (Node* n = buckets[i]; n; n = n->next) visit(n->book);
    }

    int size() const { return count; }
    int getBucketCount() const { return bucketCount; }
    double loadFactor() const { return static_cast<double>(count) / bucketCount; }

    int longestChain() const {
        int best = 0;
        for (int i = 0; i < bucketCount; i++) {
            int length = 0;
            for (Node* n = buckets[i]; n; n = n->next) length++;
            if (length > best) best = length;
        }
        return best;
    }

    // Number of books that share a bucket with an earlier book.
    int collisions() const {
        int used = 0;
        for (int i = 0; i < bucketCount; i++)
            if (buckets[i]) used++;
        return count - used;
    }

    std::size_t memoryBytes() const {
        return sizeof(*this) + bucketCount * sizeof(Node*) + count * sizeof(Node);
    }
};
