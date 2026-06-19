#pragma once
#include "work_stealing_queue.h"
#include <atomic>
#include <condition_variable>
#include <future>
#include <memory>
#include <stdexcept>
#include <thread>
#include <vector>

class ThreadPool {
private:
  // Every worker gets its own queue!
  // We use unique_ptr because std::mutex inside the queue cannot be copied or
  // moved.
  std::vector<std::unique_ptr<WorkStealingQueue>> queues;
  std::vector<std::thread> workers;

  std::atomic<bool> done;
  std::atomic<size_t> round_robin_index; // To distribute incoming work evenly
  std::atomic<int> pending_tasks; // Global counter to prevent lost wakeups

  // Sleep mechanism for when the entire pool is fully idle
  std::mutex sleep_mutex;
  std::condition_variable cv;

  // The new worker loop
  void worker_loop(size_t my_index) {
    size_t num_queues = queues.size();

    while (true) {
      std::optional<std::function<void()>> task;

      // 1. Try our own queue first (LIFO - Cache warm!)
      task = queues[my_index]->try_pop();

      // 2. If our queue is empty, be a thief! (FIFO - steal oldest work)
      if (!task) {
        for (size_t i = 1; i < num_queues; ++i) {
          size_t target_index = (my_index + i) % num_queues;
          task = queues[target_index]->try_steal();
          if (task)
            break; // Successfully stole a task, stop searching
        }
      }

      // 3. If we found a task anywhere, run it
      if (task) {
        pending_tasks--; // We claimed a task
        (*task)();
      }
      // 4. If there is absolutely no work anywhere, go to sleep
      else {
        std::unique_lock<std::mutex> lock(sleep_mutex);
        cv.wait(lock, [this] { return pending_tasks > 0 || done; });

        if (done && pending_tasks == 0) {
          return; // Pool is shutting down and all work is finished
        }
      }
    }
  }

public:
  ThreadPool(size_t num_threads = std::thread::hardware_concurrency())
      : done(false), round_robin_index(0), pending_tasks(0) {
    // Initialize the empty queues first
    for (size_t i = 0; i < num_threads; ++i) {
      queues.push_back(std::make_unique<WorkStealingQueue>());
    }

    // Then spawn the workers, passing them their specific index
    for (size_t i = 0; i < num_threads; ++i) {
      workers.emplace_back(&ThreadPool::worker_loop, this, i);
    }
  }

  ~ThreadPool() {
    done = true;
    cv.notify_all(); // Wake everyone up for shutdown
    for (std::thread &worker : workers) {
      if (worker.joinable())
        worker.join();
    }
  }

  // Submit now pushes to queues in a round-robin fashion
  template <class F, class... Args>
  auto submit(F &&f, Args &&...args)
      -> std::future<std::invoke_result_t<F, Args...>> {
    using return_type = std::invoke_result_t<F, Args...>;

    auto task = std::make_shared<std::packaged_task<return_type()>>(
        std::bind(std::forward<F>(f), std::forward<Args>(args)...));

    std::future<return_type> res = task->get_future();
    std::function<void()> wrapper = [task]() { (*task)(); };

    if (done)
      throw std::runtime_error("Cannot submit to a stopped ThreadPool");

    // Pick a queue and push the work
    size_t target_queue = round_robin_index.fetch_add(1) % queues.size();
    queues[target_queue]->push(std::move(wrapper));

    // Increment the global task counter BEFORE waking a sleeping thread
    pending_tasks++;
    cv.notify_one();

    return res;
  }

  // TEST BACKDOOR: Force a task into a specific queue to test stealing
  template <class F, class... Args>
  auto submit_to(size_t target_queue, F &&f, Args &&...args)
      -> std::future<std::invoke_result_t<F, Args...>> {
    using return_type = std::invoke_result_t<F, Args...>;

    auto task = std::make_shared<std::packaged_task<return_type()>>(
        std::bind(std::forward<F>(f), std::forward<Args>(args)...));

    std::future<return_type> res = task->get_future();
    std::function<void()> wrapper = [task]() { (*task)(); };

    if (done)
      throw std::runtime_error("Cannot submit to a stopped ThreadPool");

    // Push directly to the requested queue instead of round-robin
    queues[target_queue]->push(std::move(wrapper));

    pending_tasks++;
    cv.notify_one();

    return res;
  }
};