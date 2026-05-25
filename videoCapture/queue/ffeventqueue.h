#ifndef FFEVENTQUEUE_H
#define FFEVENTQUEUE_H

#include<iostream>
#include<queue>
#include<condition_variable>
#include<mutex>
#include<atomic>

class FFEvent;

class FFEventQueue final {
public:
    static FFEventQueue& getInstance();

    //禁用拷贝构造 + 赋值重载 → 保证全世界只有一个队列对象
    FFEventQueue(const FFEventQueue&) = delete;
    FFEventQueue& operator=(const FFEventQueue&) = delete;

    void enqueue(FFEvent* event);
    FFEvent* dequeue();
    void clearQueue();
    void wakeAllThread();

    ~FFEventQueue();

private:
    //禁止外部代码直接创建对象！
    FFEventQueue() : m_stop(false) {}

    std::queue<FFEvent*> evQueue;
    std::condition_variable cond;
    std::mutex mutex;
    std::atomic<bool> m_stop;
};

#endif // FFEVENTQUEUE_H
