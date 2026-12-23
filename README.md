# Smart Library Management System

A university Data Structures and Algorithms project: a library web app with a C++17 backend that stores the same books in three hand-written data structures and compares their performance.

## Objectives
- Implement an unsorted dynamic array, an AVL tree and a hash table from scratch.
- Keep all three synchronized behind a web interface.
- Measure insert, search, update and delete time on identical datasets.
- Choose the most suitable structure with a weighted decision matrix.

## Features
- Responsive admin-style interface with a collapsible sidebar, persistent light/dark theme, and page footer
- Dashboard with total, available and issued counts and recent books
- Add, search (choose the structure, see the time), update book details and delete (with confirmation)
- View all books from any structure; issue books to a student by name and ID, and return them
- Benchmarks at 100 / 1,000 / 10,000 / 100,000 records with graphs and a decision matrix
- Books saved to `backend/books.json`, with a backup used to recover from a damaged primary file

## Technologies
C++17, [cpp-httplib](https://github.com/yhirose/cpp-httplib) 0.18.3, [nlohmann/json](https://github.com/nlohmann/json) 3.11.3, HTML5, CSS3, vanilla JavaScript, Canvas charts.

## Data structures
| Structure | File | Key ideas |
|---|---|---|
| Unsorted array | `backend/UnsortedArray.h` | capacity doubling, linear search, swap-with-last delete |
| AVL tree | `backend/AVLTree.h` | heights, balance factor, LL/RR/LR/RL rotations, inorder traversal |
| Hash table | `backend/HashTable.h` | `id % prime`, separate chaining, rehash above load factor 0.75 |

`std::vector` appears only to return result lists and hold timing samples. None of the three structures uses an STL container. The test file uses `std::map` as an independent answer key.

## Folder structure
```
SmartLibrary/
  backend/      main.cpp (API), Book.h, UnsortedArray.h, AVLTree.h, HashTable.h,
                LibraryManager.h, Benchmark.h, Persistence.h, books.json,
                benchmark_results.json
  frontend/     seven HTML pages, css/style.css, js/
  tests/        test_structures.cpp
                test_persistence.cpp
                test_api.ps1
  third_party/  downloaded libraries
  setup-libs.bat  build.bat  run.bat
```

## Installation (Windows 11)
1. Install VS Code and its "C/C++" extension.
2. Install a **64-bit MinGW-w64** compiler. The old 32-bit "MinGW.org" compiler will not work.
   - Install [MSYS2](https://www.msys2.org), open **MSYS2 UCRT64**, and run `pacman -S mingw-w64-ucrt-x86_64-gcc`
   - Add `C:\msys64\ucrt64\bin` to the Windows `Path`, then reopen VS Code.
3. Check with `g++ --version`.
   - Verify `g++ -v` reports target `x86_64-w64-mingw32` and thread model `posix`.
4. Double-click `setup-libs.bat` (needs internet, once).

## Compile and run
1. Double-click `build.bat`, or run in the project folder:
   ```
   g++ -std=c++17 -O2 -D_WIN32_WINNT=0x0A00 -Ithird_party -Ibackend backend/main.cpp -o smartlibrary.exe -lws2_32 -static
   ```
2. Double-click `run.bat` (or run `.\smartlibrary.exe`).
3. Open **http://localhost:8080**. Do not open the HTML files directly: the server serves them, so no CORS setup is needed.

Another port: `.\smartlibrary.exe 9090`. Stop with `Ctrl+C`.

Run the structure tests:
```
g++ -std=c++17 -O2 -Ibackend tests/test_structures.cpp -o test_structures.exe
.\test_structures.exe
g++ -std=c++17 -O2 -Ithird_party -Ibackend tests/test_persistence.cpp -o test_persistence.exe
.\test_persistence.exe
powershell -ExecutionPolicy Bypass -File tests/test_api.ps1
```
The API test uses an isolated temporary copy of the sample data and removes it when finished.

## API
| Method | Path | Purpose | Status codes |
|---|---|---|---|
| GET | `/api/stats` | counts, recent books, structure details | 200 |
| GET | `/api/books?structure=array\|avl\|hash` | all books | 200, 400 |
| GET | `/api/books/{id}?structure=` | search with timing | 200, 400, 404 |
| POST | `/api/books` | add | 201, 400, 409, 415, 500 |
| PUT | `/api/books/{id}` | update title, author and category | 200, 400, 404, 415, 500 |
| PUT | `/api/books/{id}/status` | issue / return (issue body includes `status`, `studentName`, and `studentId`; returning with `status: "Available"` clears the current borrower) | 200, 400, 404, 409, 415, 500 |
| DELETE | `/api/books/{id}` | delete | 200, 400, 404, 500 |
| POST | `/api/benchmark` | run, body `{"sizes":[100,1000]}` | 200, 400, 409, 415, 500 |
| GET | `/api/benchmark/results` | last results | 200, 404, 500 |

## Benchmarking methodology
- One dataset per size (fixed random seed), identical for all three: unique even IDs in random order.
- **Insert:** all n records into an empty structure.
- **Search:** 1,000 IDs, of which 900 exist and 100 do not.
- **Update:** search for and update up to 1,000 distinct existing IDs selected across the full dataset.
- **Delete:** min(n/2, 1000) existing IDs from a full structure.
- Correctness is verified (contents, search, update, delete, AVL rules) before timing.
- One warm-up trial, then 7 timed trials (more than the required five); median, min, max and sample standard deviation are reported.
- Small batches are repeated and divided, so the clock can measure them. The order of the structures rotates between trials.
- `std::chrono::steady_clock`; no console or file I/O inside timed sections. Update timing includes the ID lookup and in-place status assignment, but excludes persistence and JSON serialization.
- Array insert does not check for duplicates, while the AVL tree and hash table do so as part of inserting. A self-checking array insert would be O(n).
- Dataset generation uses base seed `20260101` plus each size; update IDs are shuffled without replacement across the dataset. Benchmark output is saved to `backend/benchmark_results.json`.

## Complexity comparison
| Structure | Search (best / avg / worst) | Insert | Update by ID | Delete | Space |
|---|---|---|---|---|---|
| Unsorted array | O(1) / O(n) / O(n) | O(1) amortized, O(n) on resize | O(1) / O(n) / O(n) | O(1) / O(n) / O(n) | O(n) |
| AVL tree | O(1) / O(log n) / O(log n) | O(log n) | O(1) / O(log n) / O(log n) | O(log n) | O(n) |
| Hash table | O(1) / O(1) / O(n) | O(1) average, O(n) worst | O(1) average, O(n) worst | O(1) average, O(n) worst | O(n + m) |

**Collisions and load factor:** IDs that map to the same bucket share a linked list. The load factor n/m is the average list length, so average search is O(1 + n/m). The table rehashes to keep it at or below 0.75. If many IDs land in one bucket, search becomes O(n).

## Results and findings
Actual run on 2026-12-22 on Windows 11 Pro, Intel Core i5-10210U (4 cores / 8 logical processors), MSYS2 UCRT64 g++ 16.2.0, `-O2`. Each size used one warm-up and seven timed trials. Times below are measured median nanoseconds per operation; these are machine-specific. The complete result, including min/max/standard deviation and the weighted matrix, is in `backend/benchmark_results.json`.

| Records | Operation | Unsorted Array (ns/op) | AVL Tree (ns/op) | Hash Table (ns/op) |
|---:|---|---:|---:|---:|
| 100 | Insert | 143.70 | 126.21 | 127.44 |
| 100 | Search | 26.32 | 9.94 | 2.48 |
| 100 | Update | 32.45 | 12.40 | 9.05 |
| 100 | Delete | 80.48 | 74.28 | 72.88 |
| 1,000 | Insert | 124.51 | 182.74 | 129.95 |
| 1,000 | Search | 285.62 | 21.56 | 3.45 |
| 1,000 | Update | 248.38 | 28.92 | 10.88 |
| 1,000 | Delete | 222.14 | 128.74 | 66.36 |
| 10,000 | Insert | 224.32 | 394.84 | 189.26 |
| 10,000 | Search | 7,686.93 | 65.52 | 2.76 |
| 10,000 | Update | 7,243.32 | 79.62 | 15.92 |
| 10,000 | Delete | 6,433.00 | 409.80 | 69.30 |
| 100,000 | Insert | 208.83 | 822.14 | 305.52 |
| 100,000 | Search | 285,130.80 | 230.80 | 35.80 |
| 100,000 | Update | 266,329.90 | 304.40 | 141.00 |
| 100,000 | Delete | 270,899.40 | 747.80 | 249.60 |

Decision matrix from this run: Array **0.44**, AVL **0.74**, Hash **0.90**.

- The array is simple and appends cheaply, but search and delete slow down roughly in proportion to n.
- Updating by ID has the same lookup cost as searching; the array therefore also slows down substantially as n increases.
- The AVL tree scales well and is the only one that lists books in ID order.
- The hash table was fastest for ID operations. It cannot list books in order.
- Recommendation: a hash table for lookup by ID. If sorted listing mattered more, the AVL tree would be a sensible choice.

**Matrix rules:** execution efficiency uses the geometric mean of insert, search, update and delete ratios at the largest measured size. Scalability averages the measured growth exponents for search, update and delete. Memory ratings use the structures' `sizeof`-based estimates and exclude allocator overhead and dynamic string storage. Suitability and implementation complexity are judgement ratings. The thresholds are design choices, so be ready to justify them.

## Upload to GitHub
1. Install [Git](https://git-scm.com) and create a GitHub account.
2. On GitHub: **New repository**, name it `SmartLibrary`, choose **Public**, and do not add a README.
3. In the project folder:
   ```
   git init
   git add .
   git commit -m "Smart Library Management System"
   git branch -M main
   git remote add origin https://github.com/YOUR-USERNAME/SmartLibrary.git
   git push -u origin main
   ```
`.gitignore` excludes executables, downloaded third-party headers, and temporary/backup files while retaining the sample library data and actual benchmark results.
