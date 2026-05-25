#ifndef FFDECODERTHREAD_H
#define FFDECODERTHREAD_H

#include"ffthread.h"
extern "C"
{
#include"libavformat/avformat.h"
}

class FFAPacketQueue;
class FFADecoder;
class FFPlayerContext;
class FFADecoderThread : public FFThread
{
public:
    FFADecoderThread();
    virtual ~FFADecoderThread() override;

    void init(FFADecoder* aDecoder_,FFAPacketQueue* aPktQueue_);
    void wakeAllThread();
    void close();

    //返回线程是否停止
    bool peekStop();
protected:
    /**
     * @brief 线程运行函数
     * 重写基类的run方法，线程启动后执行的核心逻辑（解码循环）
     */
    virtual void run() override;

private:
    FFAPacketQueue* aPktQueue = nullptr;  // 音频数据包队列指针，用于获取待解码的数据包
    FFADecoder* aDecoder = nullptr;       // 音频解码器指针，用于执行实际的解码操作
    FFPlayerContext* playerCtx = nullptr; // 播放器上下文指针，用于关联全局播放器状态

    std::atomic<bool>stopFlag;            // 线程停止标志（原子类型），确保多线程访问的线程安全
};

#endif // FFDECODERTHREAD_H
