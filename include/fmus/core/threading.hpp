#pragma once

#include <functional>
#include <future>
#include <memory>
#include <chrono>
#include <string>

namespace fmus::core {

/**
 * @brief Task priority levels
 */
enum class TaskPriority : int {
    Low = 0,
    Normal = 1,
    High = 2,
    Critical = 3
};

/**
 * @brief Task interface
 */
class Task {
public:
    virtual ~Task() = default;
    virtual void execute() = 0;
    virtual TaskPriority getPriority() const { return TaskPriority::Normal; }
    virtual std::string getName() const { return "Task"; }
};

/**
 * @brief Function-based task implementation
 */
class FunctionTask : public Task {
public:
    explicit FunctionTask(std::function<void()> func, 
                         TaskPriority priority = TaskPriority::Normal,
                         std::string name = "FunctionTask");

    void execute() override;
    TaskPriority getPriority() const override { return priority_; }
    std::string getName() const override { return name_; }

private:
    std::function<void()> func_;
    TaskPriority priority_;
    std::string name_;
};

/**
 * @brief Thread pool for executing tasks
 */
class ThreadPool {
public:
    explicit ThreadPool(size_t numThreads = std::thread::hardware_concurrency());
    ~ThreadPool();

    // Non-copyable, non-movable
    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;
    ThreadPool(ThreadPool&&) = delete;
    ThreadPool& operator=(ThreadPool&&) = delete;

    /**
     * @brief Start the thread pool
     */
    void start();

    /**
     * @brief Stop the thread pool
     */
    void stop();

    /**
     * @brief Check if thread pool is running
     */
    bool isRunning() const;

    /**
     * @brief Submit a task for execution
     */
    void submit(std::unique_ptr<Task> task);

    /**
     * @brief Submit a function for execution
     */
    template<typename F>
    auto submit(F&& func) -> std::future<decltype(func())> {
        using ReturnType = decltype(func());
        
        auto task = std::make_shared<std::packaged_task<ReturnType()>>(
            std::forward<F>(func)
        );
        
        auto future = task->get_future();
        
        submit(std::make_unique<FunctionTask>([task]() { (*task)(); }));
        
        return future;
    }

    /**
     * @brief Submit a function with priority
     */
    template<typename F>
    auto submit(F&& func, TaskPriority priority) -> std::future<decltype(func())> {
        using ReturnType = decltype(func());
        
        auto task = std::make_shared<std::packaged_task<ReturnType()>>(
            std::forward<F>(func)
        );
        
        auto future = task->get_future();
        
        submit(std::make_unique<FunctionTask>([task]() { (*task)(); }, priority));
        
        return future;
    }

    /**
     * @brief Get number of worker threads
     */
    size_t getThreadCount() const;

    /**
     * @brief Get number of pending tasks
     */
    size_t getPendingTaskCount() const;

    /**
     * @brief Get number of active tasks
     */
    size_t getActiveTaskCount() const;

private:
    struct Impl;
    std::unique_ptr<Impl> pimpl_;
};

/**
 * @brief Event loop for asynchronous event processing
 */
class EventLoop {
public:
    EventLoop();
    ~EventLoop();

    // Non-copyable, non-movable
    EventLoop(const EventLoop&) = delete;
    EventLoop& operator=(const EventLoop&) = delete;
    EventLoop(EventLoop&&) = delete;
    EventLoop& operator=(EventLoop&&) = delete;

    /**
     * @brief Start the event loop
     */
    void start();

    /**
     * @brief Stop the event loop
     */
    void stop();

    /**
     * @brief Run the event loop (blocking)
     */
    void run();

    /**
     * @brief Check if event loop is running
     */
    bool isRunning() const;

    /**
     * @brief Post an event to be processed
     */
    void post(std::function<void()> event);

    /**
     * @brief Post a delayed event
     */
    void postDelayed(std::function<void()> event, std::chrono::milliseconds delay);

    /**
     * @brief Schedule a recurring event
     */
    void schedule(std::function<void()> event, std::chrono::milliseconds interval);

    /**
     * @brief Cancel a scheduled event (returns handle from schedule)
     */
    void cancel(int handle);

private:
    struct Impl;
    std::unique_ptr<Impl> pimpl_;
};

/**
 * @brief Timer for scheduling periodic tasks
 */
class Timer {
public:
    Timer();
    ~Timer();

    // Non-copyable, non-movable
    Timer(const Timer&) = delete;
    Timer& operator=(const Timer&) = delete;
    Timer(Timer&&) = delete;
    Timer& operator=(Timer&&) = delete;

    /**
     * @brief Start a single-shot timer
     */
    void startSingleShot(std::chrono::milliseconds delay, std::function<void()> callback);

    /**
     * @brief Start a repeating timer
     */
    void startRepeating(std::chrono::milliseconds interval, std::function<void()> callback);

    /**
     * @brief Stop the timer
     */
    void stop();

    /**
     * @brief Check if timer is active
     */
    bool isActive() const;

private:
    struct Impl;
    std::unique_ptr<Impl> pimpl_;
};

/**
 * @brief Work-stealing task queue
 */
class TaskQueue {
public:
    TaskQueue();
    ~TaskQueue();

    // Non-copyable, non-movable
    TaskQueue(const TaskQueue&) = delete;
    TaskQueue& operator=(const TaskQueue&) = delete;
    TaskQueue(TaskQueue&&) = delete;
    TaskQueue& operator=(TaskQueue&&) = delete;

    /**
     * @brief Push a task to the queue
     */
    void push(std::unique_ptr<Task> task);

    /**
     * @brief Try to pop a task from the queue
     */
    std::unique_ptr<Task> tryPop();

    /**
     * @brief Pop a task from the queue (blocking)
     */
    std::unique_ptr<Task> pop();

    /**
     * @brief Pop a task with timeout
     */
    std::unique_ptr<Task> popFor(std::chrono::milliseconds timeout);

    /**
     * @brief Check if queue is empty
     */
    bool empty() const;

    /**
     * @brief Get queue size
     */
    size_t size() const;

    /**
     * @brief Clear the queue
     */
    void clear();

private:
    struct Impl;
    std::unique_ptr<Impl> pimpl_;
};

} // namespace fmus::core
