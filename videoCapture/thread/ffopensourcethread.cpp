#include "ffopensourcethread.h"
#include"event/ffopensourceevent.h"

FFOpenSourceThread::FFOpenSourceThread()
{

}

void FFOpenSourceThread::run()
{
    while(!m_stop){
        //从事件队列中取出一个事件
        FFEvent* event = getEvent();
        if(event == nullptr){
            continue;
        }
        // 执行事件的具体工作函数
        event->work();
        // 执行完销毁事件，防止内存泄漏
        delete event;
    }
}

void FFOpenSourceThread::stop()
{
    m_stop = true;
}

FFEvent *FFOpenSourceThread::getEvent()
{
    std::unique_lock<std::mutex>lock(mutex);
    // 条件变量：进入阻塞等待：直到 线程停止 或 队列有事件
    cond.wait(lock,[this](){ return m_stop || !evQueue.empty();});

    // 从事件队列中取出队首事件
    FFEvent* event = evQueue.front();
    evQueue.pop();

    return event;
}

void FFOpenSourceThread::addEvent(FFEvent *event)
{
    std::lock_guard<std::mutex>lock(mutex);
    //进行事件入队操作
    evQueue.push(event);

    std::cerr << "add Event "<< std::endl;
    // 唤醒等待中的线程（让它去取事件
    cond.notify_one();
}
