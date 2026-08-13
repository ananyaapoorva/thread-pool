# ConcurrentTaskEngine

A high-performance, decentralized work-stealing thread pool implemented in modern C++17. 

Each worker thread owns a dedicated priority queue instead of all threads sharing one central queue; idle workers steal from neighbors instead of blocking.

## Architecture

```text
       [ Task Submission ]
               | (Round-robin)
  +------------+-------------+
  |            |             |
[Queue 0]    [Queue 1]     [Queue 2]   <-- Local Priority Heaps
  |            |             |
[Worker 0]   [Worker 1]    [Worker 2]  <-- Threads prefer local queues
  ^            |             |
  +------------+-------------+
       (Thief steals from peers if idle)
```

## Core Mechanisms
- Per-thread queues: each worker owns a std::vector-backed max-heap, guarded by its own std::mutex. Splitting the lock per-thread (instead of one global lock for the whole pool) reduces contention
- Work stealing: when a worker's local queue is empty, it tries neighbouring queues with std::try_to_lock, which fails immediately instead of blocking if the neighbour is mid-operation
- Futures: tasks are wrapped in std::packaged_task, so submit() returns a std::future for the result.
- Priority tradeoff: unlike a classic Cilk-style deque pool (owner pops LIFO from the back for cache locality, thief steals FIFO from the front), this uses a heap, so both the owner and thieves always pop the single highest-priority task, guaranteeing priority ordering at the cost of the deque's cache-locality trick.

## Benchmarks
Tested on a 10,000-task heavy trigonometric workload. The decentralized stealing architecture noticeably outperforms the C++ standard library's default async implementation by avoiding per-task OS thread creation and minimizing lock contention.

| Framework                            | Execution Time (10,000 Heavy Tasks) |
| -------------------------------------| ------------------------------------|
| `std::async` (Standard Library)      | 444 ms                              |
| `ConcurrentTaskEngine`               | 393 ms                              |

## Build Instructions
This project requires CMake and a compiler supporting C++17 (Clang, GCC 9+).

```text
mkdir build && cd build

# Build for Benchmarks
cmake -DCMAKE_BUILD_TYPE=Release ..
make
./benchmark

# Build for Debugging and ThreadSanitizer
cmake -DCMAKE_BUILD_TYPE=Debug ..
make
./correctness_tests
```

## Author
Ananya Apoorva [GitHub: @ananyaapoorva](https://github.com/ananyaapoorva)
