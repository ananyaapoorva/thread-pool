#pragma once
#include "priority_task.h"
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
  std::vector<std::unique_ptr<WorkStealingQueue>> queues;
  std::vector<std::thread> workers;

  std::atomic<bool> done;
  std::atomic<size_t> round_robin_index;
  std::atomic<int> pending_tasks;

  std::mutex sleep_mutex;
  std::condition_variable cv;

  void worker_loop(size_t my_index) {
    size_t num_queues = queues.size();

    while (true) {
      std::optional<std::function<void()>> task;

      // 1. Try our own queue
      task = queues[my_index]->try_pop();

      // 2. Steal if empty
      if (!task) {
        for (size_t i = 1; i < num_queues; ++i) {
          size_t target_index = (my_index + i) % num_queues;
          task = queues[target_index]->try_steal();
          if (task)
            break;
        }
      }

      // 3. Execute
      if (task) {
        pending_tasks--;
        (*task)();
      }
      // 4. Sleep
      else {
        std::unique_lock<std::mutex> lock(sleep_mutex);
        cv.wait(lock, [this] { return pending_tasks > 0 || done; });

        if (done && pending_tasks == 0) {
          return;
        }
      }
    }
  }

public:
  ThreadPool(size_t num_threads = std::thread::hardware_concurrency())
      : done(false), round_robin_index(0), pending_tasks(0) {
    for (size_t i = 0; i < num_threads; ++i) {
      queues.push_back(std::make_unique<WorkStealingQueue>());
    }
    for (size_t i = 0; i < num_threads; ++i) {
      workers.emplace_back(&ThreadPool::worker_loop, this, i);
    }
  }

  ~ThreadPool() {
    done = true;
    cv.notify_all();
    for (std::thread &worker : workers) {
      if (worker.joinable())
        worker.join();
    }
  }

  // NEW: First argument is now the priority (Lower number = Higher priority)
  template <class F, class... Args>
  auto submit(int priority, F &&f, Args &&...args)
      -> std::future<std::invoke_result_t<F, Args...>> {
    using return_type = std::invoke_result_t<F, Args...>;

    auto task = std::make_shared<std::packaged_task<return_type()>>(
        std::bind(std::forward<F>(f), std::forward<Args>(args)...));

    std::future<return_type> res = task->get_future();
    std::function<void()> wrapper = [task]() { (*task)(); };

    if (done)
      throw std::runtime_error("Cannot submit to a stopped ThreadPool");

    size_t target_queue = round_robin_index.fetch_add(1) % queues.size();

    // Wrap the standard function into our PriorityTask struct before pushing
    queues[target_queue]->push({priority, std::move(wrapper)});

    pending_tasks++;
    cv.notify_one();

    return res;
  }

  // NEW: Priority backdoor for targeted testing
  template <class F, class... Args>
  auto submit_to(size_t target_queue, int priority, F &&f, Args &&...args)
      -> std::future<std::invoke_result_t<F, Args...>> {
    using return_type = std::invoke_result_t<F, Args...>;

    auto task = std::make_shared<std::packaged_task<return_type()>>(
        std::bind(std::forward<F>(f), std::forward<Args>(args)...));

    std::future<return_type> res = task->get_future();
    std::function<void()> wrapper = [task]() { (*task)(); };

    if (done)
      throw std::runtime_error("Cannot submit to a stopped ThreadPool");

    queues[target_queue]->push({priority, std::move(wrapper)});

    pending_tasks++;
    cv.notify_one();

    return res;
  }
};