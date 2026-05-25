#ifndef FFOPENSOURCETHREAD_H
#define FFOPENSOURCETHREAD_H

#include"ffthread.h"
#include<queue>
#include<mutex>
#include<condition_variable>
#include<functional>
class FFEvent;


class FFOpenSourceThread : public FFThread
{
public:
    FFOpenSourceThread();

    void stop();
    void addEvent(FFEvent* event);

protected:
    virtual void run() override;
private:
    /**
     * @brief 获取队列中的事件
     * 线程安全地从事件队列头部取出事件，若无事件则阻塞等待（直到有事件或线程停止）
     * @return FFEvent* 取出的事件指针，若线程停止且队列为空则返回nullptr
     */
    FFEvent* getEvent();

private:
    // 事件队列：存储待处理的FFEvent事件指针，生产者添加，消费者取出
    std::queue<FFEvent*>evQueue;
    // 互斥锁：保护evQueue的线程安全访问（添加/取出事件时加锁）
    std::mutex mutex;
    // 条件变量：配合mutex使用，实现线程等待（无事件时阻塞）和通知（有新事件时唤醒）
    std::condition_variable cond;
};

#endif // FFOPENSOURCETHREAD_H
