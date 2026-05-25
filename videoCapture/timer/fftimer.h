#ifndef FFTIMER_H
#define FFTIMER_H

#include <functional>
#include <thread>
#include <chrono>
#include<iostream>
#include <atomic>
#include <condition_variable>
#include<QMetaObject>
#include<iomanip>

extern "C"{
#include<libavformat/avformat.h>
#include<libavutil/time.h>
}

class FFVFrameQueue;
class FFVRender;
class FFVideoPars;
class FFCapWindow;
class FFTimer {
public:
    FFTimer();
    ~FFTimer();

    /**
     * @brief 初始化定时器
     * @param frmQueue_ 视频帧队列指针，用于获取待播放的视频帧
     * @param vRender_ 视频渲染器指针，用于视频帧渲染（当前未直接使用）
     * @param capWindow_ 显示窗口指针，用于发送视频帧到UI层显示
     */
    void init(FFVFrameQueue* frmQueue_,FFVRender* vRender_,FFCapWindow* capWindow_);
    void start();
    void wait();
    void stop();
    void pause();
    void close();
    void wakeAllThread();
    //设置播放速度
    void setSpeed(float speed_);

    //获取就绪标志状态
    bool peekReadyFlag();
private:
    /**
     * @brief 定时器工作线程主函数
     * @details 循环获取视频帧并发送到显示窗口，控制帧播放的时间间隔，
     *          处理播放速度、暂停等状态
     */
    void work();

    /**
     * @brief 拷贝AVFrame的YUV数据到内部缓冲区
     * @param frame 待拷贝的FFmpeg视频帧（YUV格式）
     * @details 分别拷贝Y/U/V分量到对应的缓冲区，处理数据对齐问题
     */
    void copyYUV(AVFrame* frame);

    //设置定时器间隔 （毫秒版本） （浮点型版本） （整型版本）
    void setTimerInterval(std::chrono::milliseconds interval_);
    void setTimerInterval(double interval_);
    void setTimerInterval(int64_t interval_);

    /**
     * @brief 播放单帧视频
     * @details 从帧队列取出视频帧，通过Qt信号槽发送到显示窗口
     *          若帧为空则停止定时器
     */
    void playVideo();

private:    
    std::chrono::microseconds interval;  // 定时器时间间隔（微秒），控制每帧播放的延时

    std::thread timerTread;              // 定时器工作线程，负责循环播放视频帧
    bool m_stop;                         // 线程停止标记，控制工作线程退出循环

    FFVFrameQueue* frmQueue = nullptr;   // 视频帧队列指针，从队列获取待渲染的视频帧
    FFVideoPars* vPars = nullptr;        // 视频参数结构体指针
    FFVRender* vRender = nullptr;        // 渲染器对象指针

    std::mutex mutex;                    // 通用互斥锁，用于线程同步
    std::condition_variable cond;        // 条件变量，用于线程等待与唤醒
    std::condition_variable pauseCond;    // 暂停专用条件变量
    std::mutex pauseMutex;               // 暂停专用互斥锁

    std::atomic<bool>seekFlag;           // 拖动进度条（seek）标记，原子类型线程安全
    std::atomic<bool>pauseFlag;          // 播放暂停标记，原子类型线程安全
    uint8_t* yBuf = nullptr;             // Y分量数据缓冲区
    uint8_t* uBuf = nullptr;             // U分量数据缓冲区
    uint8_t* vBuf = nullptr;             // V分量数据缓冲区

    std::atomic<bool>speedFlag;          // 倍速播放标记
    float speed;                         // 当前播放速度值
    float speedFactor;                   // 速度计算因子

    FFCapWindow* capWindow = nullptr;    // 视频显示窗口指针
    std::atomic<bool> readyFlag ;        // 定时器就绪标记，是否可以开始播放
};

#endif // FFTIMER_H
