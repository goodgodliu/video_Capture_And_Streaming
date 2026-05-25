#ifndef FFAENCODERTHREAD_H
#define FFAENCODERTHREAD_H

#include"ffthread.h"

extern "C"{
#include<libavformat/avformat.h>
}
class FFAEncoder;
class FFAFrameQueue;
class FFMuxer;
class FFAFilter;

class FFAEncoderThread : public FFThread
{
public:
    FFAEncoderThread();
    virtual ~FFAEncoderThread()override;
    //初始化编码线程核心依赖
    void init(FFAFilter* aFilter_,FFAEncoder* aEncoder_,FFMuxer*muxer_,FFAFrameQueue* frmQueue_);

    void close();
    void wakeAllThread();
protected:
    virtual void run() override;

private:
    //初始化编码器上下文
    void initEncoder(AVFrame* frame);

private:
    FFAEncoder* aEncoder = nullptr;        // 音频编码器实例指针（核心编码逻辑执行者）
    FFAFrameQueue* frmQueue = nullptr;     // 音频帧队列指针（待编码帧的数据源）
    FFMuxer* muxer = nullptr;              // 封装器指针（负责编码后数据的封装/混流）
    AVRational audioTimeBase;              // 音频时间基（来自过滤器，用于PTS计算）

    int streamIndex = -1;                  // 音频流在封装器中的索引（-1表示未初始化）

    FFAFilter* aFilter = nullptr;          // 音频过滤器指针（提供音频时间基等信息）

    int64_t firstFramePts = 0;             // 首个音频帧的绝对PTS（用于计算相对PTS）
    bool firstFrame = true;                // 标记是否为首个音频帧（用于PTS校正初始化）
};

#endif // FFAENCODERTHREAD_H
