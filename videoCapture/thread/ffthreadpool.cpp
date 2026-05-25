#include"thread/ffthreadPool.h"
#include<iostream>
FFThreadPool::FFThreadPool()
    :m_stop(false)
{
}

FFThreadPool::~FFThreadPool()
{
    stop();
    wait();
}

void FFThreadPool::init(size_t threadCount_)
{
    // 保存线程数量
    threadCount = threadCount_;
    //循环创建threadCount个线程
    for (size_t i = 0; i < threadCount; ++i) {
        // 创建线程，绑定执行 work() 函数
        threadVec.emplace_back(std::thread(&FFThreadPool::work,this));
    }
}

void FFThreadPool::work()
{
    m_stop = false;
    while(!m_stop){
        // 从任务队列拿一个任务（没有就阻塞等待）
        std::function<void()>task = getTask();
        if(task == nullptr){
            return;
        }
        std::cout<<"task!"<<std::endl;
        // 执行任务！（真正干活）
        task();
    }
}

std::function<void()> FFThreadPool::getTask()
{
    std::unique_lock<std::mutex>lock(mutex);
    //等待：直到【线程停止】或【有任务】
    cond.wait(lock, [this]() { return m_stop || !taskQueue.empty(); });

    if(m_stop || taskQueue.empty()){
        return nullptr;
    }

    // 从任务队列取出队首任务
    std::function<void()> task = taskQueue.front();
    taskQueue.pop();
    std::cout<<"getTask"<<std::endl;
    return task;
}

void FFThreadPool::enqueueTask(std::function<void()>task)
{
    std::lock_guard<std::mutex>lock(mutex);
    // 把任务放入队列
    taskQueue.push(task);
    // 唤醒一个等待的线程，让它去取任务执行
    cond.notify_one();
}

void FFThreadPool::stop(){
    m_stop = true;
    cond.notify_all();

}

void FFThreadPool::wait()
{
    // 遍历所有线程
    for(auto& thread : threadVec){
        // 如果线程还在运行，可以等待
        if(thread.joinable()){
            //阻塞主线程，直到子线程运行结束
            thread.join();
        }
    }
}
