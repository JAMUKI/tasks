# C++局部阻塞推荐做法

本文档详细介绍了C++中处理局部阻塞的各种推荐模式和最佳实践，帮助开发者编写高效、安全的并发代码。

## 目录

1. [异步模式 (Async Pattern)](#异步模式)
2. [条件变量模式 (Condition Variable Pattern)](#条件变量模式)
3. [原子操作模式 (Atomic Pattern)](#原子操作模式)
4. [RAII模式 (Resource Acquisition Is Initialization)](#raii模式)
5. [线程池模式 (Thread Pool Pattern)](#线程池模式)
6. [Promise/Future模式](#promisefuture模式)
7. [回调模式 (Callback Pattern)](#回调模式)
8. [信号量模式 (Semaphore Pattern)](#信号量模式)
9. [最佳实践总结](#最佳实践总结)

## 异步模式

### 核心思想
使用 `std::async` 和 `std::future` 将阻塞操作移到后台线程执行，避免阻塞主线程。

### 推荐做法

```cpp
// 1. 基本异步操作
auto future = std::async(std::launch::async, []() {
    // 耗时操作
    return result;
});

// 2. 带超时的异步操作
auto status = future.wait_for(std::chrono::milliseconds(100));
if (status == std::future_status::ready) {
    auto result = future.get();
}
```

### 优点
- 简单易用
- 自动管理线程生命周期
- 支持异常传播

### 缺点
- 每次调用都会创建新线程（除非使用线程池）
- 不适合频繁的短任务

## 条件变量模式

### 核心思想
使用 `std::condition_variable` 实现线程间的同步，避免忙等待。

### 推荐做法

```cpp
std::mutex mutex;
std::condition_variable cv;
bool data_ready = false;

// 生产者
{
    std::lock_guard<std::mutex> lock(mutex);
    // 准备数据
    data_ready = true;
}
cv.notify_one(); // 通知消费者

// 消费者
std::unique_lock<std::mutex> lock(mutex);
cv.wait(lock, [] { return data_ready; });
// 处理数据
```

### 优点
- 避免忙等待，节省CPU资源
- 支持超时机制
- 线程安全

### 缺点
- 需要正确管理锁的生命周期
- 可能出现虚假唤醒

## 原子操作模式

### 核心思想
使用 `std::atomic` 进行无锁编程，避免锁竞争。

### 推荐做法

```cpp
std::atomic<int> counter{0};
std::atomic<bool> flag{false};

// 原子递增
counter.fetch_add(1, std::memory_order_relaxed);

// 原子比较交换
bool expected = false;
flag.compare_exchange_weak(expected, true, std::memory_order_acq_rel);
```

### 优点
- 无锁操作，性能高
- 避免死锁
- 适合简单的同步场景

### 缺点
- 只适用于简单的原子操作
- 内存序复杂，容易出错

## RAII模式

### 核心思想
利用对象的构造和析构自动管理资源，确保资源正确释放。

### 推荐做法

```cpp
class ScopedLock {
private:
    std::mutex& mutex_;
    std::unique_lock<std::mutex> lock_;
    
public:
    ScopedLock(std::mutex& mutex) : mutex_(mutex), lock_(mutex_) {}
    ~ScopedLock() = default; // 自动解锁
    
    // 禁用拷贝
    ScopedLock(const ScopedLock&) = delete;
    ScopedLock& operator=(const ScopedLock&) = delete;
};

// 使用
void safeOperation() {
    ScopedLock lock(mutex); // 自动加锁
    // 执行操作
    // 函数结束时自动解锁
}
```

### 优点
- 自动资源管理
- 异常安全
- 防止资源泄漏

### 缺点
- 需要正确设计RAII类
- 可能增加代码复杂度

## 线程池模式

### 核心思想
预先创建一组工作线程，避免频繁创建和销毁线程的开销。

### 推荐做法

```cpp
ThreadPool pool(4); // 创建4个工作线程

// 提交任务
auto future = pool.enqueue([](int x) {
    return x * x;
}, 5);

// 获取结果
int result = future.get();
```

### 优点
- 避免线程创建/销毁开销
- 控制并发度
- 任务队列管理

### 缺点
- 实现复杂
- 需要正确管理线程生命周期

## Promise/Future模式

### 核心思想
使用 `std::promise` 和 `std::future` 在线程间传递异步结果。

### 推荐做法

```cpp
std::future<int> asyncCalculation(int input) {
    auto promise = std::make_shared<std::promise<int>>();
    auto future = promise->get_future();
    
    std::thread([promise, input]() {
        int result = input * input;
        promise->set_value(result);
    }).detach();
    
    return future;
}
```

### 优点
- 类型安全的异步结果传递
- 支持异常传播
- 与标准库集成良好

### 缺点
- 需要手动管理线程
- 可能产生大量线程

## 回调模式

### 核心思想
使用回调函数处理异步操作的结果，避免阻塞等待。

### 推荐做法

```cpp
using Callback = std::function<void(int)>;

void asyncOperation(int input, Callback callback) {
    std::thread([input, callback]() {
        int result = input * 2;
        callback(result);
    }).detach();
}

// 使用
asyncOperation(10, [](int result) {
    std::cout << "Result: " << result << std::endl;
});
```

### 优点
- 非阻塞
- 灵活的回调处理
- 适合事件驱动编程

### 缺点
- 可能导致回调地狱
- 错误处理复杂

## 信号量模式

### 核心思想
使用信号量控制并发访问数量，限制资源使用。

### 推荐做法

```cpp
class Semaphore {
private:
    std::mutex mutex_;
    std::condition_variable condition_;
    unsigned long count_;
    
public:
    void acquire() {
        std::unique_lock<std::mutex> lock(mutex_);
        condition_.wait(lock, [this] { return count_ > 0; });
        --count_;
    }
    
    void release() {
        std::lock_guard<std::mutex> lock(mutex_);
        ++count_;
        condition_.notify_one();
    }
};
```

### 优点
- 控制并发度
- 防止资源过度使用
- 适合限流场景

### 缺点
- 可能导致死锁
- 需要正确管理信号量

## 最佳实践总结

### 1. 选择合适的模式

| 场景 | 推荐模式 | 原因 |
|------|----------|------|
| 简单异步计算 | std::async | 简单易用 |
| 生产者-消费者 | 条件变量 | 避免忙等待 |
| 计数器/标志 | 原子操作 | 无锁高性能 |
| 资源管理 | RAII | 自动管理 |
| 频繁任务 | 线程池 | 避免线程开销 |
| 复杂异步流程 | Promise/Future | 类型安全 |
| 事件处理 | 回调 | 非阻塞 |
| 限流控制 | 信号量 | 控制并发度 |

### 2. 性能考虑

- **避免忙等待**：使用条件变量而不是轮询
- **减少锁竞争**：使用原子操作或无锁数据结构
- **控制线程数量**：使用线程池而不是无限制创建线程
- **合理使用内存序**：在原子操作中选择合适的内存序

### 3. 安全性考虑

- **异常安全**：使用RAII确保资源正确释放
- **死锁预防**：按固定顺序获取锁
- **超时机制**：为阻塞操作设置超时
- **资源泄漏**：使用智能指针管理动态资源

### 4. 可维护性考虑

- **代码清晰**：选择最直观的模式
- **错误处理**：统一处理异步操作的异常
- **调试友好**：添加适当的日志和错误信息
- **测试覆盖**：为并发代码编写充分的测试

### 5. 常见陷阱

1. **虚假唤醒**：条件变量的wait应该使用循环检查
2. **ABA问题**：在无锁编程中注意ABA问题
3. **内存序错误**：原子操作的内存序选择错误
4. **线程泄漏**：忘记join或detach线程
5. **死锁**：锁的获取顺序不当

## 编译和运行

```bash
# 创建构建目录
mkdir build && cd build

# 配置项目
cmake ..

# 编译
make

# 运行示例
./bin/blocking_patterns
```

## 总结

选择合适的局部阻塞模式需要根据具体场景综合考虑性能、安全性和可维护性。建议从简单的模式开始，随着需求的复杂化逐步采用更高级的模式。始终记住：**简单、安全、高效**是并发编程的核心原则。