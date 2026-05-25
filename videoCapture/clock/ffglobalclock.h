#ifndef FFGlobalClock_H
#define FFGlobalClock_H

#include<mutex>
#include<chrono>
#include<atomic>

/**
 * @class FFGlobalClock
 * @brief 音视频全局时钟同步类（单例模式）
 * @details 用于统一管理音视频播放的时钟，提供音频时钟、视频时钟、全局时钟的读写接口，
 *          保证多线程环境下的线程安全，解决音视频同步问题。
 */
class FFGlobalClock
{


public:
    FFGlobalClock();
    /**
     * @brief 获取单例实例（懒汉式）
     * @return FFGlobalClock* 全局唯一的时钟实例指针
     * @details 静态局部变量保证线程安全（C++11及以上），仅初始化一次
     */
    static FFGlobalClock *getInstance();

    int64_t getAudioClock();             //获取音频时钟值
    int64_t getVideoClock();             //获取视频时钟值
    void setAudioClock(int64_t clock);   //设置音频时钟值
    void setVideoClock(int64_t clock);
    /**
     * @brief 初始化所有时钟为默认值
     * @details 将音频时钟、视频时钟、全局时钟重置为0，用于播放初始化/重置场景
     */
    void initClock();
    void setReadyFlag();
    bool getReadyFlag();

    void setClock(int64_t clock);
    int64_t getClock();

private:
    // 音频时钟（原子变量）：存储音频播放的当前时间戳，无锁线程安全
    std::atomic<int64_t> audioClock;
    // 视频时钟（原子变量）：存储视频播放的当前时间戳，无锁线程安全
    std::atomic<int64_t> videoClock;
    // 时钟就绪标志（原子变量）：标记音视频时钟是否完成初始化
    std::atomic<bool> readyFlag;
    // 互斥锁：保护全局时钟clock的读写操作
    std::mutex mutex;
    // 全局时钟（普通变量）：统一的音视频同步基准，需加锁访问
    int64_t clock = 0;
};

#endif // FFGlobalClock_H
