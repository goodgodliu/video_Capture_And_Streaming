#include"queue/ffeventqueue.h"
#include"thread/ffthreadpool.h"
#include"ffeventloop.h"
#include"ffevent.h"

void FFEventLoop::start() {
    m_stop = false;
    //启动线程并且绑定执行线程回调函数
    loopThread = std::thread(&FFEventLoop::work,this);
}

void FFEventLoop::stop()
{
    m_stop = true;

}

void FFEventLoop::wait()
{
    if(loopThread.joinable()){
        loopThread.join();
    }
}

void FFEventLoop::wakeAllThread()
{
    if(evQueue){
        evQueue->wakeAllThread();
    }
}


void FFEventLoop::work()
{
    while(!m_stop) {
        //从事件队列中取一个事件 用到了多态 父类指针指向子类对象
        FFEvent* event = evQueue->dequeue();
        // 如果取到空事件，跳过本次循环，继续取
        if(event == nullptr){
            continue;
        }

        threPool->submit([event]() mutable
        {
            std::cout<<"submit task"<<std::endl;
            // 执行事件真正的业务逻辑
            event->work();
            delete event;
        });
    }
}



FFEventLoop::FFEventLoop()
    :m_stop(true)
{

}

FFEventLoop::~FFEventLoop()
{
    stop();
    //判断线程池指针是否为空
    if(threPool){
        //销毁线程池对象，释放它占用的内存
        delete threPool;
        threPool = nullptr;
    }
}

void FFEventLoop::init(FFEventQueue *evQueue_, FFThreadPool *threPool_)
{
    //设置事件队列指针和线程池指针
    evQueue = evQueue_;
    threPool = threPool_;
}
