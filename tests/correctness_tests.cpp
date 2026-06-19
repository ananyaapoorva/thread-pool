#include "thread_pool.h"
#include <chrono>
#include <future>
#include <iostream>
#include <mutex>
#include <string>

std::mutex print_mutex;
void safe_print(const std::string &message) {
  std::lock_guard<std::mutex> lock(print_mutex);
  std::cout << message;
}

int main() {
  safe_print("Starting Priority Execution Test...\n");

  {
    // A 1-thread pool forces the tasks to be pulled sequentially from the heap
    ThreadPool pool(1);

    // 1. Submit a blocker task to tie up the worker thread immediately.
    auto blocker = pool.submit(0, []() {
      std::this_thread::sleep_for(std::chrono::milliseconds(200));
    });

    // 2. Quickly flood the queue with out-of-order priorities while the worker
    // sleeps. Lower number = Higher priority.
    pool.submit(10, []() { safe_print("Executed Priority 10 (Lowest)\n"); });
    pool.submit(1, []() { safe_print("Executed Priority 1  (Highest)\n"); });
    pool.submit(5, []() { safe_print("Executed Priority 5  (Medium)\n"); });
    pool.submit(3, []() { safe_print("Executed Priority 3  (High)\n"); });

  } // Destructor joins the pool

  safe_print("Priority Test complete. Clean shutdown.\n");
  return 0;
}