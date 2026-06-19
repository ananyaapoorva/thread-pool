#include "thread_pool.h"
#include <chrono>
#include <cmath>
#include <fstream>
#include <future>
#include <iostream>
#include <string>
#include <vector>

// A heavy computational task to keep the CPU busy
double heavy_task(int seed) {
  double result = seed;
  for (int i = 0; i < 10000; ++i) {
    result += std::sin(result) * std::cos(result);
  }
  return result;
}

// A helper template to time how long a function takes to run
template <typename Func>
long long run_benchmark(const std::string &name, Func test_func) {
  auto start = std::chrono::high_resolution_clock::now();

  test_func(); // Run the actual test

  auto end = std::chrono::high_resolution_clock::now();
  auto duration =
      std::chrono::duration_cast<std::chrono::milliseconds>(end - start)
          .count();

  std::cout << "[ " << name << " ] finished in: " << duration << " ms\n";
  return duration;
}

int main() {
  const int num_tasks = 10000;
  std::cout << "--- Starting Benchmarks (" << num_tasks << " tasks) ---\n\n";

  // --- Benchmark 1: std::async ---
  long long async_time =
      run_benchmark("Standard Library (std::async)", [num_tasks]() {
        std::vector<std::future<double>> futures;
        for (int i = 0; i < num_tasks; ++i) {
          // std::launch::async forces it to spawn a background thread
          futures.push_back(std::async(std::launch::async, heavy_task, i));
        }
        for (auto &f : futures)
          f.get();
      });

  // --- Benchmark 2: Custom Thread Pool ---
  long long pool_time =
      run_benchmark("ConcurrentTaskEngine (Work-Stealing)", [num_tasks]() {
        ThreadPool pool; // Automatically scales to hardware threads
        std::vector<std::future<double>> futures;
        for (int i = 0; i < num_tasks; ++i) {
          // Push all with standard priority 5
          futures.push_back(pool.submit(5, heavy_task, i));
        }
        for (auto &f : futures)
          f.get();
      });

  // --- Write to CSV (For the README later) ---
  std::ofstream csv("../results/benchmark_results.csv");
  if (csv.is_open()) {
    csv << "Framework,Time_ms\n";
    csv << "std::async," << async_time << "\n";
    csv << "ConcurrentTaskEngine," << pool_time << "\n";
    csv.close();
    std::cout
        << "\nResults successfully saved to results/benchmark_results.csv\n";
  }

  return 0;
}