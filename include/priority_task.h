#pragma once
#include <functional>

struct PriorityTask {
  int priority; // Lower number means HIGHER priority (e.g., 0 is critical, 10
                // is background)
  std::function<void()> fn;

  // We overload the < operator so C++ knows how to sort these in a heap.
  // We use > here so that lower priority numbers bubble to the top of the
  // max-heap.
  bool operator<(const PriorityTask &other) const {
    return priority > other.priority;
  }
};