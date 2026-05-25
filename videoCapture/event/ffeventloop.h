#ifndef FFEVENTLOOP_H
#define FFEVENTLOOP_H

class FFEventQueue;
class FFThreadPool;

#include<thread>
#include<atomic>

/**
 * @brief 事件循环核心类
 * @details 负责从事件队列中循环取出事件，并提交到线程池进行异步处理，
 *          提供启动、停止、等待等生命周期管理接口，以及唤醒线程的功能
 */
class FFEventLoop {
public:
    explicit FFEventLoop();
    ~FFEventLoop();
    void init(FFEventQueue* evQueue_, FFThreadPool* threPool_);
    void start();
    void stop();
    void wait();

    void wakeAllThread();
private:
    void work();

private:
    FFEventQueue* evQueue;      // 事件队列指针，关联外部传入的事件队列
    FFThreadPool* threPool;     // 线程池指针，关联外部传入的线程池

    std::thread loopThread;     // 事件循环线程对象，执行work函数
    std::atomic<bool> m_stop;   // 原子布尔变量，标记事件循环是否停止（线程安全）

};


#endif // EVENT_LOOP_HPP
