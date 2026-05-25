#ifndef FFVDECODERTHREAD_H
#define FFVDECODERTHREAD_H


#include"ffthread.h"
extern "C"
{
#include<libavformat/avformat.h>
#include<libavutil/time.h>
}

class FFVPacketQueue;
class FFVDecoder;
class FFPlayerContext;

class FFVDecoderThread : public FFThread
{
public:
    FFVDecoderThread();
    virtual ~FFVDecoderThread() override;

    void init(FFVDecoder* vDecoder_,FFVPacketQueue* vPktQueue_);
    void wakeAllThread();
    void close();

    bool peekStop();
protected:
    virtual void run() override;

private:
    void sendEndEvent();
private:
    FFVPacketQueue* vPktQueue = nullptr;  // 视频数据包队列指针，管理待解码的视频数据包
    FFVDecoder* vDecoder = nullptr;      // 视频解码器指针，负责实际的视频解码操作
    FFPlayerContext* playerCtx = nullptr;// 播放器上下文指针，关联线程与播放器全局上下文
    std::atomic<bool>stopFlag;           // 是否停止标志，保证多线程下的线程安全访问
};

#endif // FFVDECODERTHREAD_H
