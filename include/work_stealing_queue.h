#pragma once
#include "priority_task.h"
#include <algorithm>
#include <mutex>
#include <optional>
#include <vector>

class WorkStealingQueue {
private:
  // Using a vector backing so we can use std::make_heap
  std::vector<PriorityTask> heap;
  std::mutex queue_mutex;

public:
  void push(PriorityTask task) {
    std::lock_guard<std::mutex> lock(queue_mutex);
    heap.push_back(std::move(task));
    // Sorts the vector so the highest priority item is at heap.front()
    std::push_heap(heap.begin(), heap.end());
  }

  // Owner pops the highest priority task
  std::optional<std::function<void()>> try_pop() {
    std::lock_guard<std::mutex> lock(queue_mutex);
    if (heap.empty())
      return std::nullopt;

    // Moves the highest priority item to the back of the vector
    std::pop_heap(heap.begin(), heap.end());
    auto task = std::move(heap.back().fn);
    heap.pop_back();

    return task;
  }

  // Thieves ALSO steal the highest priority task (The Tradeoff)
  std::optional<std::function<void()>> try_steal() {
    std::unique_lock<std::mutex> lock(queue_mutex, std::try_to_lock);
    if (!lock.owns_lock() || heap.empty())
      return std::nullopt;

    std::pop_heap(heap.begin(), heap.end());
    auto task = std::move(heap.back().fn);
    heap.pop_back();

    return task;
  }

  bool empty() {
    std::lock_guard<std::mutex> lock(queue_mutex);
    return heap.empty();
  }
};