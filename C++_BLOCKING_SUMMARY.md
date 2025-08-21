# C++局部阻塞推荐做法总结

## 核心原则

1. **避免全局阻塞**：不要让整个程序或主线程被阻塞
2. **最小化阻塞范围**：只在必要时和最小范围内进行阻塞
3. **提供超时机制**：为所有阻塞操作设置合理的超时
4. **使用异步模式**：优先考虑异步而非同步操作

## 推荐模式对比

| 模式 | 适用场景 | 优点 | 缺点 | 复杂度 |
|------|----------|------|------|--------|
| **std::async** | 简单异步计算 | 简单易用，自动管理线程 | 每次创建新线程 | 低 |
| **条件变量** | 生产者-消费者 | 避免忙等待，高效 | 需要正确管理锁 | 中 |
| **原子操作** | 简单同步场景 | 无锁，高性能 | 只适用于简单操作 | 低 |
| **RAII** | 资源管理 | 自动管理，异常安全 | 需要设计RAII类 | 中 |
| **线程池** | 频繁任务 | 避免线程开销，控制并发 | 实现复杂 | 高 |
| **Promise/Future** | 复杂异步流程 | 类型安全，异常传播 | 手动管理线程 | 中 |
| **回调** | 事件处理 | 非阻塞，灵活 | 回调地狱，错误处理复杂 | 中 |
| **信号量** | 限流控制 | 控制并发度 | 可能死锁 | 中 |

## 快速选择指南

### 简单场景
```cpp
// 一次性异步计算
auto future = std::async(std::launch::async, []() {
    return expensive_calculation();
});
int result = future.get();
```

### 生产者-消费者
```cpp
std::condition_variable cv;
std::mutex mutex;
bool data_ready = false;

// 生产者
{
    std::lock_guard<std::mutex> lock(mutex);
    // 准备数据
    data_ready = true;
}
cv.notify_one();

// 消费者
std::unique_lock<std::mutex> lock(mutex);
cv.wait(lock, [] { return data_ready; });
```

### 计数器/标志
```cpp
std::atomic<int> counter{0};
std::atomic<bool> flag{false};

counter.fetch_add(1);
flag.store(true);
```

### 资源管理
```cpp
class ScopedLock {
    std::unique_lock<std::mutex> lock_;
public:
    ScopedLock(std::mutex& mutex) : lock_(mutex) {}
    // 自动解锁
};

void safe_operation() {
    ScopedLock lock(mutex);
    // 操作
    // 自动解锁
}
```

### 频繁任务
```cpp
ThreadPool pool(4);
auto future = pool.enqueue([](int x) { return x * x; }, 5);
int result = future.get();
```

## 最佳实践

### 1. 性能优化
- ✅ 使用条件变量避免忙等待
- ✅ 使用原子操作减少锁竞争
- ✅ 使用线程池避免频繁创建线程
- ❌ 避免轮询等待
- ❌ 避免过度使用锁

### 2. 安全性
- ✅ 使用RAII自动管理资源
- ✅ 为阻塞操作设置超时
- ✅ 按固定顺序获取锁
- ✅ 使用智能指针管理动态资源
- ❌ 避免死锁
- ❌ 避免资源泄漏

### 3. 可维护性
- ✅ 选择最直观的模式
- ✅ 统一错误处理
- ✅ 添加适当的日志
- ✅ 编写充分的测试
- ❌ 避免过度复杂的并发逻辑

## 常见陷阱

1. **虚假唤醒**：条件变量wait应该使用循环检查
2. **ABA问题**：无锁编程中的经典问题
3. **内存序错误**：原子操作的内存序选择
4. **线程泄漏**：忘记join或detach
5. **死锁**：锁的获取顺序不当

## 调试技巧

1. **使用调试器**：设置断点观察线程状态
2. **添加日志**：记录关键操作的执行顺序
3. **使用工具**：Valgrind、ThreadSanitizer等
4. **简化问题**：先在小规模上验证逻辑

## 总结

选择合适的局部阻塞模式需要根据具体场景综合考虑：

- **简单任务** → std::async
- **同步需求** → 条件变量
- **性能关键** → 原子操作
- **资源管理** → RAII
- **频繁任务** → 线程池
- **复杂流程** → Promise/Future
- **事件驱动** → 回调
- **限流需求** → 信号量

记住：**简单、安全、高效**是并发编程的核心原则。