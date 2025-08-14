#include <fmus/core/threading.hpp>
#include <spdlog/spdlog.h>
#include <thread>
#include <vector>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <future>
#include <chrono>
#include <unordered_map>
#include <algorithm>

namespace fmus::core {

// FunctionTask implementation
FunctionTask::FunctionTask(std::function<void()> func, TaskPriority priority, std::string name)
    : func_(std::move(func)), priority_(priority), name_(std::move(name)) {}

void FunctionTask::execute() {
    if (func_) {
        func_();
    }
}

// ThreadPool implementation
struct ThreadPool::Impl {
    std::vector<std::thread> workers;
    std::queue<std::unique_ptr<Task>> task_queue;
    std::mutex queue_mutex;
    std::condition_variable condition;
    std::atomic<bool> running{false};
    std::atomic<size_t> active_tasks{0};
    size_t thread_count;

    explicit Impl(size_t numThreads) : thread_count(numThreads) {}
};

ThreadPool::ThreadPool(size_t numThreads) : pimpl_(std::make_unique<Impl>(numThreads)) {}

ThreadPool::~ThreadPool() {
    stop();
}

void ThreadPool::start() {
    if (pimpl_->running.load()) {
        return;
    }

    pimpl_->running.store(true);
    pimpl_->workers.reserve(pimpl_->thread_count);

    for (size_t i = 0; i < pimpl_->thread_count; ++i) {
        pimpl_->workers.emplace_back([this] {
            while (pimpl_->running.load()) {
                std::unique_ptr<Task> task;

                {
                    std::unique_lock<std::mutex> lock(pimpl_->queue_mutex);
                    pimpl_->condition.wait(lock, [this] {
                        return !pimpl_->running.load() || !pimpl_->task_queue.empty();
                    });

                    if (!pimpl_->running.load()) {
                        break;
                    }

                    if (!pimpl_->task_queue.empty()) {
                        task = std::move(pimpl_->task_queue.front());
                        pimpl_->task_queue.pop();
                    }
                }

                if (task) {
                    pimpl_->active_tasks.fetch_add(1);
                    try {
                        task->execute();
                    } catch (const std::exception& e) {
                        spdlog::error("Task '{}' threw exception: {}", task->getName(), e.what());
                    } catch (...) {
                        spdlog::error("Task '{}' threw unknown exception", task->getName());
                    }
                    pimpl_->active_tasks.fetch_sub(1);
                }
            }
        });
    }

    spdlog::info("ThreadPool started with {} threads", pimpl_->thread_count);
}

void ThreadPool::stop() {
    if (!pimpl_->running.load()) {
        return;
    }

    pimpl_->running.store(false);
    pimpl_->condition.notify_all();

    for (auto& worker : pimpl_->workers) {
        if (worker.joinable()) {
            worker.join();
        }
    }

    pimpl_->workers.clear();
    
    // Clear remaining tasks
    std::lock_guard<std::mutex> lock(pimpl_->queue_mutex);
    while (!pimpl_->task_queue.empty()) {
        pimpl_->task_queue.pop();
    }

    spdlog::info("ThreadPool stopped");
}

bool ThreadPool::isRunning() const {
    return pimpl_->running.load();
}

void ThreadPool::submit(std::unique_ptr<Task> task) {
    if (!pimpl_->running.load()) {
        spdlog::warn("ThreadPool not running, dropping task: {}", task->getName());
        return;
    }

    {
        std::lock_guard<std::mutex> lock(pimpl_->queue_mutex);
        pimpl_->task_queue.push(std::move(task));
    }
    pimpl_->condition.notify_one();
}

size_t ThreadPool::getThreadCount() const {
    return pimpl_->thread_count;
}

size_t ThreadPool::getPendingTaskCount() const {
    std::lock_guard<std::mutex> lock(pimpl_->queue_mutex);
    return pimpl_->task_queue.size();
}

size_t ThreadPool::getActiveTaskCount() const {
    return pimpl_->active_tasks.load();
}

// EventLoop implementation
struct EventLoop::Impl {
    std::thread worker_thread;
    std::queue<std::function<void()>> event_queue;
    std::vector<std::pair<std::chrono::steady_clock::time_point, std::function<void()>>> delayed_queue;
    std::mutex queue_mutex;
    std::condition_variable condition;
    std::atomic<bool> running{false};
    std::atomic<int> next_handle{1};
    std::unordered_map<int, std::pair<std::chrono::steady_clock::time_point, std::chrono::milliseconds>> scheduled_events;
    std::mutex scheduled_mutex;
};

EventLoop::EventLoop() : pimpl_(std::make_unique<Impl>()) {}

EventLoop::~EventLoop() {
    stop();
}

void EventLoop::start() {
    if (pimpl_->running.load()) {
        return;
    }

    pimpl_->running.store(true);
    pimpl_->worker_thread = std::thread([this] { run(); });
    spdlog::info("EventLoop started");
}

void EventLoop::stop() {
    if (!pimpl_->running.load()) {
        return;
    }

    pimpl_->running.store(false);
    pimpl_->condition.notify_all();

    if (pimpl_->worker_thread.joinable()) {
        pimpl_->worker_thread.join();
    }

    spdlog::info("EventLoop stopped");
}

void EventLoop::run() {
    while (pimpl_->running.load()) {
        std::function<void()> event;
        auto now = std::chrono::steady_clock::now();

        {
            std::unique_lock<std::mutex> lock(pimpl_->queue_mutex);
            
            // Process delayed events
            auto it = pimpl_->delayed_queue.begin();
            while (it != pimpl_->delayed_queue.end()) {
                if (it->first <= now) {
                    pimpl_->event_queue.push(std::move(it->second));
                    it = pimpl_->delayed_queue.erase(it);
                } else {
                    ++it;
                }
            }

            // Wait for events or timeout
            auto timeout = std::chrono::milliseconds(100);
            if (!pimpl_->delayed_queue.empty()) {
                // Find the earliest event
                auto earliest = std::min_element(pimpl_->delayed_queue.begin(), pimpl_->delayed_queue.end(),
                    [](const auto& a, const auto& b) { return a.first < b.first; });
                if (earliest != pimpl_->delayed_queue.end() && earliest->first > now) {
                    timeout = std::chrono::duration_cast<std::chrono::milliseconds>(earliest->first - now);
                }
            }

            pimpl_->condition.wait_for(lock, timeout, [this] {
                return !pimpl_->running.load() || !pimpl_->event_queue.empty();
            });

            if (!pimpl_->running.load()) {
                break;
            }

            if (!pimpl_->event_queue.empty()) {
                event = std::move(pimpl_->event_queue.front());
                pimpl_->event_queue.pop();
            }
        }

        if (event) {
            try {
                event();
            } catch (const std::exception& e) {
                spdlog::error("Event threw exception: {}", e.what());
            } catch (...) {
                spdlog::error("Event threw unknown exception");
            }
        }

        // Process scheduled recurring events
        {
            std::lock_guard<std::mutex> lock(pimpl_->scheduled_mutex);
            auto it = pimpl_->scheduled_events.begin();
            while (it != pimpl_->scheduled_events.end()) {
                if (it->second.first <= now) {
                    // Reschedule for next interval
                    it->second.first = now + it->second.second;
                    ++it;
                } else {
                    ++it;
                }
            }
        }
    }
}

bool EventLoop::isRunning() const {
    return pimpl_->running.load();
}

void EventLoop::post(std::function<void()> event) {
    if (!pimpl_->running.load()) {
        spdlog::warn("EventLoop not running, dropping event");
        return;
    }

    {
        std::lock_guard<std::mutex> lock(pimpl_->queue_mutex);
        pimpl_->event_queue.push(std::move(event));
    }
    pimpl_->condition.notify_one();
}

void EventLoop::postDelayed(std::function<void()> event, std::chrono::milliseconds delay) {
    if (!pimpl_->running.load()) {
        spdlog::warn("EventLoop not running, dropping delayed event");
        return;
    }

    auto execute_time = std::chrono::steady_clock::now() + delay;
    {
        std::lock_guard<std::mutex> lock(pimpl_->queue_mutex);
        pimpl_->delayed_queue.emplace_back(execute_time, std::move(event));
    }
    pimpl_->condition.notify_one();
}

void EventLoop::schedule(std::function<void()> event, std::chrono::milliseconds interval) {
    if (!pimpl_->running.load()) {
        spdlog::warn("EventLoop not running, cannot schedule event");
        return;
    }

    int handle = pimpl_->next_handle.fetch_add(1);
    auto next_time = std::chrono::steady_clock::now() + interval;

    {
        std::lock_guard<std::mutex> lock(pimpl_->scheduled_mutex);
        pimpl_->scheduled_events[handle] = {next_time, interval};
    }

    // Schedule the first execution
    postDelayed([this, handle, event = std::move(event)]() mutable {
        // Execute the event
        try {
            event();
        } catch (const std::exception& e) {
            spdlog::error("Scheduled event threw exception: {}", e.what());
        }

        // Check if still scheduled and reschedule
        {
            std::lock_guard<std::mutex> lock(pimpl_->scheduled_mutex);
            auto it = pimpl_->scheduled_events.find(handle);
            if (it != pimpl_->scheduled_events.end()) {
                auto interval = it->second.second;
                postDelayed([this, handle, event, interval]() mutable {
                    // Recursive scheduling
                    schedule(std::move(event), interval);
                }, interval);
            }
        }
    }, interval);
}

void EventLoop::cancel(int handle) {
    std::lock_guard<std::mutex> lock(pimpl_->scheduled_mutex);
    pimpl_->scheduled_events.erase(handle);
}

// Timer implementation
struct Timer::Impl {
    std::thread timer_thread;
    std::atomic<bool> active{false};
    std::atomic<bool> stop_requested{false};
    std::function<void()> callback;
    std::chrono::milliseconds interval{0};
    bool repeating = false;
};

Timer::Timer() : pimpl_(std::make_unique<Impl>()) {}

Timer::~Timer() {
    stop();
}

void Timer::startSingleShot(std::chrono::milliseconds delay, std::function<void()> callback) {
    stop();

    pimpl_->callback = std::move(callback);
    pimpl_->interval = delay;
    pimpl_->repeating = false;
    pimpl_->active.store(true);
    pimpl_->stop_requested.store(false);

    pimpl_->timer_thread = std::thread([this] {
        std::this_thread::sleep_for(pimpl_->interval);
        
        if (!pimpl_->stop_requested.load() && pimpl_->callback) {
            try {
                pimpl_->callback();
            } catch (const std::exception& e) {
                spdlog::error("Timer callback threw exception: {}", e.what());
            }
        }
        
        pimpl_->active.store(false);
    });
}

void Timer::startRepeating(std::chrono::milliseconds interval, std::function<void()> callback) {
    stop();

    pimpl_->callback = std::move(callback);
    pimpl_->interval = interval;
    pimpl_->repeating = true;
    pimpl_->active.store(true);
    pimpl_->stop_requested.store(false);

    pimpl_->timer_thread = std::thread([this] {
        while (!pimpl_->stop_requested.load()) {
            std::this_thread::sleep_for(pimpl_->interval);
            
            if (!pimpl_->stop_requested.load() && pimpl_->callback) {
                try {
                    pimpl_->callback();
                } catch (const std::exception& e) {
                    spdlog::error("Timer callback threw exception: {}", e.what());
                }
            }
        }
        
        pimpl_->active.store(false);
    });
}

void Timer::stop() {
    if (!pimpl_->active.load()) {
        return;
    }

    pimpl_->stop_requested.store(true);
    
    if (pimpl_->timer_thread.joinable()) {
        pimpl_->timer_thread.join();
    }
    
    pimpl_->active.store(false);
}

bool Timer::isActive() const {
    return pimpl_->active.load();
}

// TaskQueue implementation
struct TaskQueue::Impl {
    std::queue<std::unique_ptr<Task>> queue;
    std::mutex mutex;
    std::condition_variable condition;
};

TaskQueue::TaskQueue() : pimpl_(std::make_unique<Impl>()) {}
TaskQueue::~TaskQueue() = default;

void TaskQueue::push(std::unique_ptr<Task> task) {
    {
        std::lock_guard<std::mutex> lock(pimpl_->mutex);
        pimpl_->queue.push(std::move(task));
    }
    pimpl_->condition.notify_one();
}

std::unique_ptr<Task> TaskQueue::tryPop() {
    std::lock_guard<std::mutex> lock(pimpl_->mutex);
    if (pimpl_->queue.empty()) {
        return nullptr;
    }
    
    auto task = std::move(pimpl_->queue.front());
    pimpl_->queue.pop();
    return task;
}

std::unique_ptr<Task> TaskQueue::pop() {
    std::unique_lock<std::mutex> lock(pimpl_->mutex);
    pimpl_->condition.wait(lock, [this] { return !pimpl_->queue.empty(); });
    
    auto task = std::move(pimpl_->queue.front());
    pimpl_->queue.pop();
    return task;
}

std::unique_ptr<Task> TaskQueue::popFor(std::chrono::milliseconds timeout) {
    std::unique_lock<std::mutex> lock(pimpl_->mutex);
    if (pimpl_->condition.wait_for(lock, timeout, [this] { return !pimpl_->queue.empty(); })) {
        auto task = std::move(pimpl_->queue.front());
        pimpl_->queue.pop();
        return task;
    }
    return nullptr;
}

bool TaskQueue::empty() const {
    std::lock_guard<std::mutex> lock(pimpl_->mutex);
    return pimpl_->queue.empty();
}

size_t TaskQueue::size() const {
    std::lock_guard<std::mutex> lock(pimpl_->mutex);
    return pimpl_->queue.size();
}

void TaskQueue::clear() {
    std::lock_guard<std::mutex> lock(pimpl_->mutex);
    while (!pimpl_->queue.empty()) {
        pimpl_->queue.pop();
    }
}

} // namespace fmus::core
