#include "ffglobalclock.h"

FFGlobalClock::FFGlobalClock()
    :audioClock(0),videoClock(0),readyFlag(false)
{}

FFGlobalClock *FFGlobalClock::getInstance()
{
    static FFGlobalClock* clock = new FFGlobalClock();
    return clock;
}

int64_t FFGlobalClock::getAudioClock()
{
    return audioClock.load(std::memory_order_acquire);
}

int64_t FFGlobalClock::getVideoClock()
{
    return videoClock.load(std::memory_order_acquire);
}


void FFGlobalClock::setAudioClock(int64_t clock)
{
    audioClock.store(clock,std::memory_order_release);
}

void FFGlobalClock::setVideoClock(int64_t clock)
{
    videoClock.store(clock,std::memory_order_release);
}

void FFGlobalClock::initClock()
{
    audioClock.store(0,std::memory_order_relaxed);
    videoClock.store(0,std::memory_order_relaxed);
    clock = 0;
}

//设置时钟就绪标志为true
void FFGlobalClock::setReadyFlag()
{
    readyFlag.store(true,std::memory_order_acquire);
}

bool FFGlobalClock::getReadyFlag()
{
    return readyFlag.load(std::memory_order_release);
}

/**
 * @brief 设置全局时钟值（线程安全）
 * @param clock 要设置的全局时钟值
 * @details 使用互斥锁保护普通变量clock，防止多线程读写竞争
 */
void FFGlobalClock::setClock(int64_t clock_)
{
    std::lock_guard<std::mutex>lock(mutex);
    clock = clock_;
}

/**
 * @brief 获取全局时钟值（线程安全）
 * @return int64_t 全局时钟的当前值
 * @details 使用互斥锁保护普通变量clock，保证读取到完整的赋值结果
 */
int64_t FFGlobalClock::getClock()
{
    std::lock_guard<std::mutex>lock(mutex);
    return clock;
}



