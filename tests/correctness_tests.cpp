#include "thread_pool.h"
#include <chrono>
#include <future>
#include <iostream>
#include <map>
#include <mutex>
#include <string>
#include <vector>

int main() {
  std::cout << "Starting Uneven Workload Test...\n";

  // A map to count how many tasks each thread completed
  std::map<std::thread::id, int> tasks_completed_by_thread;
  std::mutex map_mutex;

  {
    ThreadPool pool(4);
    std::vector<std::future<void>> results;

    std::cout << "Submitting 5,000 tasks ONLY to Queue 0...\n";

    // Push all 5,000 tasks directly to thread 0's queue
    for (int i = 0; i < 5000; ++i) {
      results.push_back(pool.submit_to(0, [&]() {
        // Simulate a tiny amount of math/work
        int x = 0;
        for (int j = 0; j < 100; ++j)
          x += j;

        // Log that this specific thread completed a task
        std::lock_guard<std::mutex> lock(map_mutex);
        tasks_completed_by_thread[std::this_thread::get_id()]++;
      }));
    }

    // Wait for all 5,000 tasks to finish
    for (auto &fut : results) {
      fut.get();
    }
    std::cout << "All 5,000 tasks finished.\n\n";
  } // Pool shuts down here

  // Print the final scoreboard
  std::cout << "--- Final Execution Scoreboard ---\n";
  int total_threads_used = 0;

  for (const auto &[thread_id, count] : tasks_completed_by_thread) {
    std::cout << "Thread " << thread_id << " completed " << count
              << " tasks.\n";
    total_threads_used++;
  }

  if (total_threads_used > 1) {
    std::cout << "\nSUCCESS: Work stealing is actively working! Multiple "
                 "threads shared the load.\n";
  } else {
    std::cout << "\nFAIL: Only one thread did all the work. Stealing failed.\n";
  }

  return 0;
}