// Stand-alone test of the three structures (needs no external libraries).
// g++ -std=c++17 -O2 -Ibackend tests/test_structures.cpp -o test_structures
#include <cstdio>
#include <map>       // used ONLY here, as an independent answer key
#include <random>
#include <set>
#include <stdexcept>
#include "Benchmark.h"
#include "LibraryManager.h"

#define CHECK(c) do { if (!(c)) { std::printf("FAILED line %d: %s\n", __LINE__, #c); return 1; } } while (0)

int main() {
    bool rejectedEmptySamples = false;
    try { (void)bench::summarise({}, 1); }
    catch (const std::invalid_argument&) { rejectedEmptySamples = true; }
    CHECK(rejectedEmptySamples);

    bool rejectedOneSample = false;
    try { (void)bench::summarise({1.0}, 1); }
    catch (const std::invalid_argument&) { rejectedOneSample = true; }
    CHECK(rejectedOneSample);

    bool rejectedZeroOperations = false;
    try { (void)bench::summarise({1.0, 2.0}, 0); }
    catch (const std::invalid_argument&) { rejectedZeroOperations = true; }
    CHECK(rejectedZeroOperations);

    bool rejectedDefaultStat = false;
    try { (void)bench::Stat().perOpNs(); }
    catch (const std::logic_error&) { rejectedDefaultStat = true; }
    CHECK(rejectedDefaultStat);

    bool rejectedEmptyDataset = false;
    try { (void)bench::makeDataset(0); }
    catch (const std::invalid_argument&) { rejectedEmptyDataset = true; }
    CHECK(rejectedEmptyDataset);

    bool rejectedSingleSizeMatrix = false;
    try { (void)bench::decide({bench::SizeResult{}}); }
    catch (const std::invalid_argument&) { rejectedSingleSizeMatrix = true; }
    CHECK(rejectedSingleSizeMatrix);

    const bench::Dataset updateDataset = bench::makeDataset(10000);
    CHECK(updateDataset.updates.size() == 1000);
    std::map<int, std::size_t> arrayPositions;
    for (std::size_t i = 0; i < updateDataset.books.size(); i++)
        arrayPositions[updateDataset.books[i].id] = i;
    std::set<int> updateIds(updateDataset.updates.begin(), updateDataset.updates.end());
    CHECK(updateIds.size() == updateDataset.updates.size());
    int updatesInFirstHalf = 0;
    for (int id : updateDataset.updates)
        if (arrayPositions[id] < updateDataset.books.size() / 2) updatesInFirstHalf++;
    CHECK(updatesInFirstHalf > 350 && updatesInFirstHalf < 650);

    LibraryManager lib;
    std::map<int, std::string> expected;
    std::map<int, std::string> expectedStatus;
    std::mt19937 rng(7);
    for (int step = 0; step < 40000; step++) {
        int id = 1 + rng() % 2000;
        int action = rng() % 6;
        if (action <= 1) {
            Book b; b.id = id; b.title = "T" + std::to_string(step); b.author = "A"; b.category = "C";
            CHECK(lib.add(b) == !expected.count(id));
            expected.emplace(id, b.title);
            expectedStatus.emplace(id, "Available");
        } else if (action == 2) {
            bool existed = expected.erase(id) == 1;
            expectedStatus.erase(id);
            CHECK(lib.remove(id) == existed);
        } else if (action == 3) {
            std::string title = "U" + std::to_string(step);
            bool existed = expected.count(id) == 1;
            CHECK(lib.updateDetails(id, title, "Updated author", "Updated category") == existed);
            if (existed) expected[id] = title;
        } else if (action == 4) {
            std::string status = step % 2 == 0 ? "Issued" : "Available";
            bool existed = expected.count(id) == 1;
            CHECK(lib.setStatus(id, status) == existed);
            if (existed) expectedStatus[id] = status;
        } else {
            for (Structure s : {Structure::Array, Structure::AVL, Structure::Hash}) {
                Book* f = lib.find(id, s);
                CHECK((f != nullptr) == (expected.count(id) == 1));
                if (f) {
                    CHECK(f->title == expected[id]);
                    CHECK(f->status == expectedStatus[id]);
                }
            }
        }
        CHECK(lib.treeRef().isValid());
        CHECK(lib.tableRef().loadFactor() <= HashTable::MAX_LOAD);
        if (step % 500 == 0) CHECK(lib.inSync());
    }
    std::vector<Book> sorted = lib.list(Structure::AVL);
    CHECK(sorted.size() == expected.size());
    std::size_t i = 0;
    for (auto& kv : expected) CHECK(sorted[i++].id == kv.first);
    for (auto& kv : expected) CHECK(lib.remove(kv.first));
    CHECK(lib.size() == 0 && lib.inSync());

    // All four rotation cases: LL, RR, LR, RL
    int cases[4][3] = {{3, 2, 1}, {1, 2, 3}, {3, 1, 2}, {1, 3, 2}};
    for (auto& c : cases) {
        AVLTree t;
        for (int id : c) { Book b; b.id = id; t.insert(b); }
        CHECK(t.isValid() && t.treeHeight() == 2 && t.rootBalance() == 0);
    }

    HashTable collisions;
    for (int id : {1, 12, 23}) { Book b; b.id = id; collisions.insert(b); }
    CHECK(collisions.longestChain() == 3 && collisions.collisions() == 2);
    CHECK(collisions.search(12) && collisions.remove(12));
    CHECK(!collisions.search(12) && collisions.longestChain() == 2);

    std::printf("All tests passed.\n");
    return 0;
}
