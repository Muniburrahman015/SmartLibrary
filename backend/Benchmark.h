// Benchmark.h - times insert, search, update and delete on the three structures.
// Uses its own temporary structures, so the real library is never touched.
#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include "AVLTree.h"
#include "HashTable.h"
#include "UnsortedArray.h"

namespace bench {

const int TRIALS = 7;        // timed repetitions (the assignment needs at least 5)
const int SEED = 20260101;   // fixed seed: every run uses the same datasets
static_assert(TRIALS >= 5, "Benchmarks require at least five timed trials");

struct Stat {                // times are in microseconds for one whole batch
    double median = 0, min = 0, max = 0, stddev = 0;
    int operations = 0;      // operations in one batch
    double perOpNs() const {
        if (operations <= 0) throw std::logic_error("Benchmark operation count must be positive");
        return median * 1000.0 / operations;
    }
};

struct StructureResult {
    Stat insert, search, update, remove;
    std::size_t memoryBytes = 0;
};

struct SizeResult {
    int records = 0;
    StructureResult s[3];    // 0 = array, 1 = AVL, 2 = hash
};

struct Dataset {
    std::vector<Book> books;        // IDs in random order
    std::vector<int> queries;       // IDs to search for (every 10th is missing)
    std::vector<int> updates;       // distinct randomly selected existing IDs
    std::vector<int> deletions;     // distinct existing IDs to delete
    int expectedHits = 0;
};

inline Dataset makeDataset(int n) {
    if (n <= 0) throw std::invalid_argument("Benchmark dataset size must be positive");
    std::mt19937 rng(SEED + n);
    Dataset d;
    d.books.resize(n);
    for (int i = 0; i < n; i++) {
        Book& b = d.books[i];
        b.id = (i + 1) * 2;          // even IDs only, so any odd ID is a miss
        b.title = "Book " + std::to_string(b.id);
        b.author = "Author " + std::to_string(i % 500);
        b.category = "General";
        b.seq = i + 1;
    }
    std::shuffle(d.books.begin(), d.books.end(), rng);

    std::uniform_int_distribution<int> pick(0, n - 1);
    for (int i = 0; i < 1000; i++) {
        int id = d.books[pick(rng)].id;
        if (i % 10 == 9) id += 1;
        else d.expectedHits++;
        d.queries.push_back(id);
    }

    std::vector<int> updateCandidates;
    updateCandidates.reserve(n);
    for (const Book& b : d.books) updateCandidates.push_back(b.id);
    std::shuffle(updateCandidates.begin(), updateCandidates.end(), rng);
    updateCandidates.resize(std::min(n, 1000));
    d.updates = std::move(updateCandidates);

    for (const Book& b : d.books) d.deletions.push_back(b.id);
    std::shuffle(d.deletions.begin(), d.deletions.end(), rng);
    d.deletions.resize(std::min(n / 2, 1000));
    return d;
}

using Clock = std::chrono::steady_clock;
inline double microsSince(Clock::time_point start) {
    return std::chrono::duration<double, std::micro>(Clock::now() - start).count();
}

inline void require(bool ok, const char* what) {
    if (!ok) throw std::runtime_error(std::string("Correctness check failed: ") + what);
}

template <class T> bool structureValid(const T&) { return true; }
inline bool structureValid(const AVLTree& t) { return t.isValid(); }

// Checks that s holds exactly the expected IDs.
template <class T>
void verifyContents(const T& s, std::vector<int> expected) {
    std::vector<int> actual;
    s.forEach([&](const Book& b) { actual.push_back(b.id); });
    std::sort(actual.begin(), actual.end());
    std::sort(expected.begin(), expected.end());
    require(actual == expected && s.size() == (int)expected.size(), "stored IDs differ");
    require(structureValid(s), "AVL rules broken");
}

// Untimed check of insert, search and delete, done before any timing is recorded.
template <class T>
void verify(const Dataset& d) {
    T s;
    std::vector<int> ids;
    for (const Book& b : d.books) { s.insert(b); ids.push_back(b.id); }
    verifyContents(s, ids);
    for (int id : d.queries) {
        Book* found = s.search(id);
        if (id % 2) require(!found, "found a missing ID");
        else require(found && found->id == id && found->title == "Book " + std::to_string(id),
                     "search returned the wrong book");
    }
    for (int id : d.updates) {
        Book* found = s.search(id);
        require(found, "update target was not found");
        found->status = "Issued";
        require(found->status == "Issued", "update failed");
    }
    for (int id : d.deletions) require(s.remove(id) && !s.search(id), "delete failed");
    std::vector<int> gone = d.deletions, left;
    std::sort(gone.begin(), gone.end());
    for (int id : ids)
        if (!std::binary_search(gone.begin(), gone.end(), id)) left.push_back(id);
    verifyContents(s, left);
}

struct Sample { double insert, search, update, remove; std::size_t memory; };

// One timed trial. For small n the batch is repeated several times so the total
// is long enough for the clock to measure, then divided by the repeat count.
template <class T>
Sample trial(const Dataset& d) {
    const int n = (int)d.books.size();
    const int copies = std::max(1, 10000 / n);
    Sample out{};

    std::vector<std::unique_ptr<T>> s;
    for (int c = 0; c < copies; c++) s.emplace_back(new T());

    auto start = Clock::now();                       // INSERT n records
    for (auto& one : s)
        for (const Book& b : d.books) one->insert(b);
    out.insert = microsSince(start) / copies;
    out.memory = s[0]->memoryBytes();

    const int rounds = 20;                           // SEARCH the query list
    long long hits = 0;
    start = Clock::now();
    for (int r = 0; r < (n <= 10000 ? rounds : 1); r++)
        for (int id : d.queries)
            if (s[0]->search(id)) hits++;
    int done = n <= 10000 ? rounds : 1;
    out.search = microsSince(start) / done;
    require(hits == (long long)d.expectedHits * done, "wrong number of search hits");

    const int updateRounds = n <= 10000 ? rounds : 1;
    long long updated = 0;
    start = Clock::now();
    for (int r = 0; r < updateRounds; r++)
        for (int id : d.updates) {
            Book* book = s[0]->search(id);
            if (book) {
                book->status = "Issued";
                updated++;
            }
        }
    out.update = microsSince(start) / updateRounds;
    require(updated == (long long)d.updates.size() * updateRounds,
            "wrong number of updated records");
    for (int id : d.updates) {
        Book* book = s[0]->search(id);
        require(book && book->status == "Issued", "update did not change the record");
    }

    long long removed = 0;
    start = Clock::now();                            // DELETE from full structures
    for (auto& one : s)
        for (int id : d.deletions) removed += one->remove(id);
    out.remove = microsSince(start) / copies;
    require(removed == (long long)d.deletions.size() * copies, "wrong number of deletions");
    return out;
}

inline Stat summarise(std::vector<double> v, int operations) {
    if (v.size() < 2)
        throw std::invalid_argument("Benchmark summary requires at least two samples");
    if (operations <= 0)
        throw std::invalid_argument("Benchmark summary requires a positive operation count");
    Stat s;
    std::sort(v.begin(), v.end());
    s.operations = operations;
    s.min = v.front();
    s.max = v.back();
    s.median = v[v.size() / 2];
    double mean = 0, sq = 0;
    for (double x : v) mean += x / v.size();
    for (double x : v) sq += (x - mean) * (x - mean);
    s.stddev = std::sqrt(sq / (v.size() - 1));
    return s;
}

inline SizeResult run(int n) {
    Dataset d = makeDataset(n);
    verify<UnsortedArray>(d);
    verify<AVLTree>(d);
    verify<HashTable>(d);

    std::vector<double> ins[3], sea[3], upd[3], del[3];
    SizeResult result;
    result.records = n;

    for (int t = -1; t < TRIALS; t++) {       // trial -1 is a warm-up, not recorded
        for (int k = 0; k < 3; k++) {
            int which = (k + t + 1) % 3;      // rotate the order to reduce bias
            Sample x = which == 0 ? trial<UnsortedArray>(d)
                     : which == 1 ? trial<AVLTree>(d)
                                  : trial<HashTable>(d);
            if (t < 0) continue;
            ins[which].push_back(x.insert);
            sea[which].push_back(x.search);
            upd[which].push_back(x.update);
            del[which].push_back(x.remove);
            result.s[which].memoryBytes = x.memory;
        }
    }
    for (int i = 0; i < 3; i++) {
        result.s[i].insert = summarise(ins[i], n);
        result.s[i].search = summarise(sea[i], (int)d.queries.size());
        result.s[i].update = summarise(upd[i], (int)d.updates.size());
        result.s[i].remove = summarise(del[i], (int)d.deletions.size());
    }
    return result;
}

// ---------------- Weighted decision matrix ----------------
// Score = sum of (weight x rating / 5). The first three ratings are computed
// from the measurements; the last two are engineering judgement.
struct Matrix {
    int rating[3][5];
    double score[3];
    double timeRatio[3], bytesPerRecord[3], growth[3];
};

const double WEIGHT[5] = {0.30, 0.20, 0.20, 0.20, 0.10};

inline int ratingFor(double value, const double (&limit)[4]) {
    for (int i = 0; i < 4; i++)
        if (value <= limit[i]) return 5 - i;
    return 1;
}

// Needs at least two sizes, sorted from small to large.
inline Matrix decide(const std::vector<SizeResult>& r) {
    if (r.size() < 2)
        throw std::invalid_argument("Decision matrix requires results for at least two sizes");
    const SizeResult& first = r.front();
    const SizeResult& last = r.back();
    if (first.records <= 0 || last.records <= first.records)
        throw std::invalid_argument("Decision matrix sizes must be positive and increasing");
    Matrix m{};
    const double timeLimits[4]   = {1.5, 3, 10, 100};
    const double memoryLimits[4] = {1.10, 1.25, 1.5, 2};
    const double growthLimits[4] = {0.15, 0.35, 0.6, 0.85};

    double best[4] = {1e300, 1e300, 1e300, 1e300}, leastMemory = 1e300;
    for (int i = 0; i < 3; i++) {
        best[0] = std::min(best[0], last.s[i].insert.perOpNs());
        best[1] = std::min(best[1], last.s[i].search.perOpNs());
        best[2] = std::min(best[2], last.s[i].update.perOpNs());
        best[3] = std::min(best[3], last.s[i].remove.perOpNs());
        leastMemory = std::min(leastMemory, (double)last.s[i].memoryBytes);
    }
    for (int i = 0; i < 3; i++) {
        const StructureResult& a = first.s[i];
        const StructureResult& b = last.s[i];
        // Geometric mean of "how many times slower than the fastest".
        const double ratios[4] = {
            b.insert.perOpNs() / best[0], b.search.perOpNs() / best[1],
            b.update.perOpNs() / best[2], b.remove.perOpNs() / best[3]
        };
        double logRatio = 0;
        for (double ratio : ratios) logRatio += std::log(ratio);
        m.timeRatio[i] = std::exp(logRatio / 4);
        m.bytesPerRecord[i] = (double)b.memoryBytes / last.records;
        // Growth exponent k in time ~ n^k (0 = constant, 1 = linear).
        double sizes = std::log((double)last.records / first.records);
        double ks = std::log(b.search.perOpNs() / a.search.perOpNs()) / sizes;
        double ku = std::log(b.update.perOpNs() / a.update.perOpNs()) / sizes;
        double kd = std::log(b.remove.perOpNs() / a.remove.perOpNs()) / sizes;
        m.growth[i] = (std::max(0.0, ks) + std::max(0.0, ku) +
                       std::max(0.0, kd)) / 3;

        m.rating[i][0] = ratingFor(m.timeRatio[i], timeLimits);
        m.rating[i][1] = ratingFor(b.memoryBytes / leastMemory, memoryLimits);
        m.rating[i][2] = ratingFor(m.growth[i], growthLimits);
    }
    const int suitability[3] = {2, 5, 4};
    const int simplicity[3]  = {5, 2, 4};
    for (int i = 0; i < 3; i++) {
        m.rating[i][3] = suitability[i];
        m.rating[i][4] = simplicity[i];
        m.score[i] = 0;
        for (int c = 0; c < 5; c++) m.score[i] += WEIGHT[c] * m.rating[i][c] / 5.0;
    }
    return m;
}

} // namespace bench
