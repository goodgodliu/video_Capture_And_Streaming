#include"ffthread.h"


FFThread::FFThread()
    :m_stop(true)
{

}

FFThread::~FFThread()
{
    if(m_thread.joinable()){
        m_thread.join();
    }
}

void FFThread::stop()
{
    m_stop = true;
}

void FFThread::wait()
{
    bool flag = m_thread.joinable();
    if(flag){
        // 阻塞当前线程，直到子线程运行结束
        m_thread.join();
        std::cerr<<"thread id:"<<std::this_thread::get_id()<<" join!"<<std::endl;
    }
}

void FFThread::start()
{
    m_stop = false;
    if(!m_stop){
        //创建并启动线程，绑定回调函数为run() 函数，并执行
        m_thread = std::thread(&FFThread::run, this);
    }
}

