#ifndef FFAFilterThread_H
#define FFAFilterThread_H

#include"ffthread.h"
#include<mutex>
#include<condition_variable>


extern "C"{
#include<libavutil/time.h>
}

class FFAFrameQueue;
class FFAFilter;
class AVFrame;

/**
 * @brief FFAFilterThread类
 * 继承自FFThread的音频滤镜处理线程类，主要负责：
 * 1. 管理音频源（系统音频/麦克风）的开启/关闭
 * 2. 处理音频帧的读取、混音、滤镜处理
 * 3. 控制编码流程的启动、停止、暂停
 * 4. 调节系统音频和麦克风音量
 */
class FFAFilterThread : public FFThread
{
public:
    FFAFilterThread();
    virtual ~FFAFilterThread() override;

    void openAudioSource(int audioType);
    void closeAudioSource(int audioType);
    void init(FFAFrameQueue* frmQueue1_,FFAFrameQueue* frmQueue2_, FFAFilter* filter_);

    void startEncoder();
    void stopEncoder();
    void pauseEncoder();

    void setAudioVolume(double value);
    void setMicrophoneVolume(double value);

    bool peekStart();
    void wakeAllThread();
protected:
    virtual void run() override;

private:
    /**
     * @brief 生成静音音频帧
     * 当无有效音频源时，生成静音帧填充，避免编码中断
     * @return 生成的静音AVFrame指针（需外部释放）
     */
    AVFrame* generateMuteFrame();
private:
    // 音频帧队列指针 - 系统音频
    FFAFrameQueue* frmQueue1 = nullptr;
    // 音频帧队列指针 - 麦克风
    FFAFrameQueue* frmQueue2 = nullptr;
    // 音频滤镜处理类指针，负责混音、音量调节等
    FFAFilter* filter = nullptr;

    // 存储从队列取出的系统音频帧
    AVFrame* audioFrame = nullptr;
    // 存储从队列取出的麦克风音频帧
    AVFrame* microphoneFrame = nullptr;

    // 编码器激活标志（原子变量，线程安全）
    std::atomic<bool>encoderFlag;
    // 系统音频源激活标志（原子变量，线程安全）
    std::atomic<bool>audioFlag;
    // 麦克风音频源激活标志（原子变量，线程安全）
    std::atomic<bool>microphoneFlag;
    // 暂停状态标志（原子变量，线程安全）
    std::atomic<bool>pauseFlag;

    // 线程同步互斥锁，用于条件变量和暂停逻辑的原子操作
    std::mutex mutex;
    // 条件变量，用于线程的等待/唤醒
    std::condition_variable cond;
    // 累计暂停时长（单位：微秒，原子变量）
    std::atomic<int64_t> pauseTime;
    // 上一次暂停的时间戳（单位：微秒，原子变量）
    std::atomic<int64_t>  lastPauseTime;
};

#endif // FFAFilterThread_H
