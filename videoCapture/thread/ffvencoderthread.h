#ifndef FFVEncoderThread_H
#define FFVEncoderThread_H

#include"ffthread.h"

extern "C"{
#include<libavformat/avformat.h>
}

class FFVEncoderPars;
class FFVEncoder;
class FFVFrameQueue;
class FFVideoPars;
class FFMuxer;
class FFVFilter;

class FFVEncoderThread : public FFThread
{
public:
    FFVEncoderThread();
    virtual ~FFVEncoderThread()override;

    void init(FFVFilter* vFilter_,FFVEncoder*vEncoder_,FFMuxer*muxer_,FFVFrameQueue* frmQueue_);
    void wakeAllThread();
    void close();

protected:
    virtual void run() override;
private:
    void initEncoder(AVFrame*frame);

private:
    FFVEncoder* vEncoder = nullptr;      // 视频编码器实例指针，负责核心编码逻辑
    FFVFrameQueue* frmQueue = nullptr;   // 视频帧队列，存储待编码的原始/滤镜处理后帧
    FFMuxer* muxer = nullptr;            // 复用器实例，负责将编码后的包写入输出容器

    int streamIndex = -1;                // 复用器中视频流的索引，-1表示未初始化
    FFVFilter* vFilter = nullptr;        // 视频滤镜处理器，用于获取帧的时间基、帧率等参数

    AVRational timeBase;                 // 视频流的时间基（来自滤镜输出）
    AVRational frameRate;                // 视频帧率（来自滤镜输出）

    int64_t firstFramePts = 0;           // 第一帧的绝对PTS，作为后续帧相对PTS的基准
    bool firstFrame = true;              // 标记是否是处理的第一帧，用于初始化PTS基准
};

#endif // FFVEncoderThread_H
