#include <iostream>
#include <thread>
#include <future>
#include <chrono>
#include <mutex>
#include <condition_variable>
#include <queue>
#include <atomic>
#include <functional>
#include <memory>
#include <vector>

/**
 * C++局部阻塞推荐做法示例
 * 
 * 本文档展示了C++中处理局部阻塞的各种推荐模式和最佳实践
 */

// ============================================================================
// 1. 使用 std::future 和 std::async 进行异步操作
// ============================================================================

class AsyncPattern {
public:
    // 推荐做法1: 使用 std::async 进行异步计算
    static int asyncComputation(int value) {
        // 启动异步任务，不阻塞当前线程
        auto future = std::async(std::launch::async, [value]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            return value * 2;
        });
        
        // 只在需要结果时才阻塞
        return future.get(); // 这里会阻塞直到结果可用
    }
    
    // 推荐做法2: 使用 std::future 的 wait_for 避免无限阻塞
    static bool asyncComputationWithTimeout(int value, int timeout_ms) {
        auto future = std::async(std::launch::async, [value]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            return value * 2;
        });
        
        // 使用超时机制避免无限阻塞
        auto status = future.wait_for(std::chrono::milliseconds(timeout_ms));
        if (status == std::future_status::ready) {
            std::cout << "Result: " << future.get() << std::endl;
            return true;
        } else {
            std::cout << "Operation timed out" << std::endl;
            return false;
        }
    }
};

// ============================================================================
// 2. 使用条件变量进行线程间通信
// ============================================================================

class ConditionVariablePattern {
private:
    std::mutex mutex_;
    std::condition_variable cv_;
    bool data_ready_ = false;
    std::queue<int> data_queue_;

public:
    // 生产者：非阻塞方式添加数据
    void produce(int value) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            data_queue_.push(value);
            data_ready_ = true;
        }
        cv_.notify_one(); // 通知等待的消费者
    }
    
    // 消费者：使用条件变量避免忙等待
    int consume() {
        std::unique_lock<std::mutex> lock(mutex_);
        
        // 推荐做法：使用条件变量等待，避免忙等待
        cv_.wait(lock, [this] { return data_ready_; });
        
        int value = data_queue_.front();
        data_queue_.pop();
        
        if (data_queue_.empty()) {
            data_ready_ = false;
        }
        
        return value;
    }
    
    // 推荐做法：带超时的等待
    bool consumeWithTimeout(int& value, int timeout_ms) {
        std::unique_lock<std::mutex> lock(mutex_);
        
        auto status = cv_.wait_for(lock, 
                                  std::chrono::milliseconds(timeout_ms),
                                  [this] { return data_ready_; });
        
        if (status) {
            value = data_queue_.front();
            data_queue_.pop();
            
            if (data_queue_.empty()) {
                data_ready_ = false;
            }
            return true;
        }
        return false;
    }
};

// ============================================================================
// 3. 使用原子操作避免锁竞争
// ============================================================================

class AtomicPattern {
private:
    std::atomic<int> counter_{0};
    std::atomic<bool> flag_{false};

public:
    // 推荐做法：使用原子操作进行无锁编程
    void incrementCounter() {
        counter_.fetch_add(1, std::memory_order_relaxed);
    }
    
    int getCounter() const {
        return counter_.load(std::memory_order_acquire);
    }
    
    // 使用原子标志进行线程同步
    void setFlag() {
        flag_.store(true, std::memory_order_release);
    }
    
    bool checkFlag() const {
        return flag_.load(std::memory_order_acquire);
    }
    
    // 推荐做法：使用 compare_exchange_weak 进行原子比较交换
    bool trySetFlag() {
        bool expected = false;
        return flag_.compare_exchange_weak(expected, true, 
                                         std::memory_order_acq_rel);
    }
};

// ============================================================================
// 4. 使用 RAII 模式管理资源
// ============================================================================

class RAIIPattern {
private:
    std::mutex mutex_;
    std::atomic<bool> shutdown_{false};

public:
    // 推荐做法：使用 RAII 自动管理锁
    class ScopedLock {
    private:
        std::mutex& mutex_;
        std::unique_lock<std::mutex> lock_;
        
    public:
        ScopedLock(std::mutex& mutex) : mutex_(mutex), lock_(mutex_) {}
        
        // 自动解锁，无需手动调用
        ~ScopedLock() = default;
        
        // 禁用拷贝
        ScopedLock(const ScopedLock&) = delete;
        ScopedLock& operator=(const ScopedLock&) = delete;
    };
    
    void safeOperation() {
        ScopedLock lock(mutex_); // 自动加锁
        // 执行操作
        std::cout << "Performing safe operation..." << std::endl;
        // 函数结束时自动解锁
    }
    
    // 推荐做法：使用智能指针管理动态资源
    std::unique_ptr<int> createResource() {
        return std::make_unique<int>(42);
    }
    
    void useResource() {
        auto resource = createResource();
        // 使用资源，无需手动释放
        std::cout << "Resource value: " << *resource << std::endl;
        // 函数结束时自动释放
    }
};

// ============================================================================
// 5. 使用线程池模式避免频繁创建销毁线程
// ============================================================================

class ThreadPool {
private:
    std::vector<std::thread> workers_;
    std::queue<std::function<void()>> tasks_;
    std::mutex queue_mutex_;
    std::condition_variable condition_;
    std::atomic<bool> stop_{false};

public:
    ThreadPool(size_t threads) {
        for (size_t i = 0; i < threads; ++i) {
            workers_.emplace_back([this] {
                while (true) {
                    std::function<void()> task;
                    {
                        std::unique_lock<std::mutex> lock(queue_mutex_);
                        
                        // 推荐做法：使用条件变量等待任务
                        condition_.wait(lock, [this] { 
                            return stop_ || !tasks_.empty(); 
                        });
                        
                        if (stop_ && tasks_.empty()) {
                            return;
                        }
                        
                        task = std::move(tasks_.front());
                        tasks_.pop();
                    }
                    task(); // 执行任务
                }
            });
        }
    }
    
    // 推荐做法：使用模板和完美转发
    template<class F, class... Args>
    auto enqueue(F&& f, Args&&... args) 
        -> std::future<typename std::invoke_result<F, Args...>::type> {
        
        using return_type = typename std::invoke_result<F, Args...>::type;
        
        auto task = std::make_shared<std::packaged_task<return_type()>>(
            std::bind(std::forward<F>(f), std::forward<Args>(args)...)
        );
        
        std::future<return_type> res = task->get_future();
        {
            std::unique_lock<std::mutex> lock(queue_mutex_);
            if (stop_) {
                throw std::runtime_error("enqueue on stopped ThreadPool");
            }
            tasks_.emplace([task]() { (*task)(); });
        }
        condition_.notify_one();
        return res;
    }
    
    ~ThreadPool() {
        {
            std::unique_lock<std::mutex> lock(queue_mutex_);
            stop_ = true;
        }
        condition_.notify_all();
        for (std::thread& worker : workers_) {
            worker.join();
        }
    }
};

// ============================================================================
// 6. 使用 Promise/Future 模式进行异步结果传递
// ============================================================================

class PromiseFuturePattern {
public:
    // 推荐做法：使用 std::promise 和 std::future 传递异步结果
    static std::future<int> asyncCalculation(int input) {
        auto promise = std::make_shared<std::promise<int>>();
        auto future = promise->get_future();
        
        std::thread([promise, input]() {
            // 模拟耗时计算
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            int result = input * input;
            promise->set_value(result); // 设置结果
        }).detach();
        
        return future;
    }
    
    // 推荐做法：处理异常情况
    static std::future<int> asyncCalculationWithException(int input) {
        auto promise = std::make_shared<std::promise<int>>();
        auto future = promise->get_future();
        
        std::thread([promise, input]() {
            try {
                if (input < 0) {
                    throw std::invalid_argument("Negative input not allowed");
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                int result = input * input;
                promise->set_value(result);
            } catch (...) {
                promise->set_exception(std::current_exception());
            }
        }).detach();
        
        return future;
    }
};

// ============================================================================
// 7. 使用回调模式避免阻塞
// ============================================================================

class CallbackPattern {
public:
    using Callback = std::function<void(int)>;
    
    // 推荐做法：使用回调函数处理异步结果
    static void asyncOperation(int input, Callback callback) {
        std::thread([input, callback]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            int result = input * 2;
            callback(result); // 通过回调返回结果
        }).detach();
    }
    
    // 推荐做法：使用 lambda 表达式简化回调
    static void demonstrateCallback() {
        asyncOperation(10, [](int result) {
            std::cout << "Callback received result: " << result << std::endl;
        });
    }
};

// ============================================================================
// 8. 使用信号量控制并发访问
// ============================================================================

class Semaphore {
private:
    std::mutex mutex_;
    std::condition_variable condition_;
    unsigned long count_;

public:
    Semaphore(unsigned long count = 0) : count_(count) {}
    
    void release() {
        std::lock_guard<std::mutex> lock(mutex_);
        ++count_;
        condition_.notify_one();
    }
    
    void acquire() {
        std::unique_lock<std::mutex> lock(mutex_);
        condition_.wait(lock, [this] { return count_ > 0; });
        --count_;
    }
    
    bool try_acquire() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (count_ > 0) {
            --count_;
            return true;
        }
        return false;
    }
};

class SemaphorePattern {
private:
    Semaphore semaphore_{3}; // 最多允许3个并发访问

public:
    void limitedConcurrencyOperation(int id) {
        semaphore_.acquire(); // 获取信号量
        
        std::cout << "Thread " << id << " starting operation" << std::endl;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        std::cout << "Thread " << id << " finished operation" << std::endl;
        
        semaphore_.release(); // 释放信号量
    }
};

// ============================================================================
// 主函数：演示各种模式
// ============================================================================

int main() {
    std::cout << "=== C++局部阻塞推荐做法演示 ===" << std::endl;
    
    // 1. 异步模式演示
    std::cout << "\n1. 异步模式演示:" << std::endl;
    int result = AsyncPattern::asyncComputation(5);
    std::cout << "Async result: " << result << std::endl;
    
    AsyncPattern::asyncComputationWithTimeout(10, 150);
    
    // 2. 条件变量模式演示
    std::cout << "\n2. 条件变量模式演示:" << std::endl;
    ConditionVariablePattern cv_pattern;
    
    std::thread producer([&cv_pattern]() {
        for (int i = 0; i < 3; ++i) {
            cv_pattern.produce(i);
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    });
    
    std::thread consumer([&cv_pattern]() {
        for (int i = 0; i < 3; ++i) {
            int value = cv_pattern.consume();
            std::cout << "Consumed: " << value << std::endl;
        }
    });
    
    producer.join();
    consumer.join();
    
    // 3. 原子操作模式演示
    std::cout << "\n3. 原子操作模式演示:" << std::endl;
    AtomicPattern atomic_pattern;
    
    std::vector<std::thread> atomic_threads;
    for (int i = 0; i < 5; ++i) {
        atomic_threads.emplace_back([&atomic_pattern]() {
            for (int j = 0; j < 1000; ++j) {
                atomic_pattern.incrementCounter();
            }
        });
    }
    
    for (auto& thread : atomic_threads) {
        thread.join();
    }
    
    std::cout << "Final counter: " << atomic_pattern.getCounter() << std::endl;
    
    // 4. RAII模式演示
    std::cout << "\n4. RAII模式演示:" << std::endl;
    RAIIPattern raii_pattern;
    raii_pattern.safeOperation();
    raii_pattern.useResource();
    
    // 5. 线程池模式演示
    std::cout << "\n5. 线程池模式演示:" << std::endl;
    ThreadPool pool(4);
    std::vector<std::future<int>> futures;
    
    for (int i = 0; i < 8; ++i) {
        futures.emplace_back(pool.enqueue([i]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            return i * i;
        }));
    }
    
    for (auto& future : futures) {
        std::cout << "Thread pool result: " << future.get() << std::endl;
    }
    
    // 6. Promise/Future模式演示
    std::cout << "\n6. Promise/Future模式演示:" << std::endl;
    auto future1 = PromiseFuturePattern::asyncCalculation(5);
    std::cout << "Promise/Future result: " << future1.get() << std::endl;
    
    auto future2 = PromiseFuturePattern::asyncCalculationWithException(-1);
    try {
        int result = future2.get();
        std::cout << "Result: " << result << std::endl;
    } catch (const std::exception& e) {
        std::cout << "Exception caught: " << e.what() << std::endl;
    }
    
    // 7. 回调模式演示
    std::cout << "\n7. 回调模式演示:" << std::endl;
    CallbackPattern::demonstrateCallback();
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    
    // 8. 信号量模式演示
    std::cout << "\n8. 信号量模式演示:" << std::endl;
    SemaphorePattern semaphore_pattern;
    std::vector<std::thread> semaphore_threads;
    
    for (int i = 0; i < 6; ++i) {
        semaphore_threads.emplace_back([&semaphore_pattern, i]() {
            semaphore_pattern.limitedConcurrencyOperation(i);
        });
    }
    
    for (auto& thread : semaphore_threads) {
        thread.join();
    }
    
    std::cout << "\n=== 演示完成 ===" << std::endl;
    return 0;
}