#pragma once
#include <deque>
#include <functional>
#include <mutex>
#include <optional>

class WorkStealingQueue {
private:
  // A type alias to make the code highly readable
  using Task = std::function<void()>;

  std::deque<Task> deque;
  std::mutex queue_mutex;

public:
  // Owner pushes to the front
  void push(Task task) {
    std::lock_guard<std::mutex> lock(queue_mutex);
    deque.push_front(std::move(task));
  }

  // Owner pops from the front (LIFO for better cache locality)
  std::optional<Task> try_pop() {
    std::lock_guard<std::mutex> lock(queue_mutex);
    if (deque.empty()) {
      return std::nullopt;
    }
    auto task = std::move(deque.front());
    deque.pop_front();
    return task;
  }

  // Thieves steal from the back (FIFO for oldest work)
  std::optional<Task> try_steal() {
    // std::try_to_lock attempts to grab the mutex. If it's already locked,
    // it DOES NOT block. It just returns immediately.
    std::unique_lock<std::mutex> lock(queue_mutex, std::try_to_lock);

    // Check if we actually got the lock. If not, someone else is using the
    // queue, so bail out.
    if (!lock.owns_lock()) {
      return std::nullopt;
    }

    if (deque.empty()) {
      return std::nullopt;
    }

    auto task = std::move(deque.back());
    deque.pop_back();
    return task;
  }

  bool empty() {
    std::lock_guard<std::mutex> lock(queue_mutex);
    return deque.empty();
  }
};