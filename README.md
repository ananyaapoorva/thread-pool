# ConcurrentTaskEngine

A high-performance, decentralized work-stealing thread pool implemented in modern C++17. 

Unlike standard centralized thread pools where workers contend over a single mutex, `ConcurrentTaskEngine` gives each worker its own dedicated priority queue. This drastically reduces lock contention, maximizes cache locality, and ensures even load balancing via non-blocking work stealing.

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

## Core Mechanisms & Synchronization Primitives
- Decentralized Queues: Each thread owns a local `std::vector`-backed Max-Heap. Threads pop from their own heap first.
- Work Stealing (`std::try_to_lock`): If a worker's local queue is empty, it attempts to steal from a neighbor. Thieves use non-blocking try_lock to avoid deadlocking or stalling while the owner is modifying their queue.
- Futures & Promises (`std::packaged_task`): Tasks are wrapped in futures, allowing asynchronous, thread-safe return values without manual polling.
- Spurious Wakeup Protection (`std::condition_variable`): A global std::atomic<int> pending_tasks counter prevents lost wakeups and ensures threads only sleep when the entire pool is truly idle.

## The Priority Tradeoff
A standard Cilk-style work-stealing pool uses a double-ended queue (Deque): the owner pops from the back (LIFO, cache-warm), and the thief steals from the front (FIFO, cache-cold).

However, this engine introduces Strict Task Priority. Because a traditional heap dynamically sorts elements, the concept of a strict "front" and "back" is lost. The architectural resolution applied here mandates that both owners and thieves pop the highest-priority item via `std::pop_heap`. We trade the spatial LIFO/FIFO split to guarantee that critical tasks execute first, regardless of which thread handles them.

## Benchmarks
Tested on a 10,000-task heavy trigonometric workload (Release build, -O3). The decentralized stealing architecture noticeably outperforms the C++ standard library's default async implementation by avoiding per-task OS thread creation and minimizing lock contention.

| Framework                            | Execution Time (10,000 Heavy Tasks) |
| -------------------------------------| ------------------------------------|
| `std::async` (Standard Library)      | 444 ms                              |
| `ConcurrentTaskEngine`               | 393 ms                              |

## Build Instructions
This project requires CMake and a compiler supporting C++17 (e.g., Apple Clang, GCC 9+).

```text
mkdir build && cd build

# Build for Benchmarks (Maximum Performance)
cmake -DCMAKE_BUILD_TYPE=Release ..
make
./benchmark

# Build for Debugging (Includes ThreadSanitizer)
cmake -DCMAKE_BUILD_TYPE=Debug ..
make
./correctness_tests
```

## Author
Ananya Apoorva [GitHub: @ananyaapoorva](https://github.com/ananyaapoorva)