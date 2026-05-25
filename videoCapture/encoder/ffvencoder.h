#ifndef FFVEncoder_H
#define FFVEncoder_H

#include<mutex>
extern "C"
{
#include<libavformat/avformat.h>
#include<libavutil/time.h>
#include<libavcodec/avcodec.h>
}


class FFVPacketQueue;

struct FFVEncoderPars{
    int width;
    int height;
    int biteRate; //视频比特率（bps），每秒视频产生的数据量大小
    enum AVPixelFormat videoFmt;
    AVRational frameRate; // 视频帧率（分子/分母，如30/1表示30fps）
};

class FFVEncoder
{
public:
    FFVEncoder();
    ~FFVEncoder();

    void init(FFVPacketQueue* pktQueue_);
    void close();
    void wakeAllThread();

    int encode(AVFrame* frame,int streamIndex,int64_t pts,AVRational timeBase);
    AVCodecContext *getCodecCtx();
    FFVEncoderPars* getEncoderPars();
    void initVideo(AVFrame* frame,AVRational fps);

private:
    void printError(int ret);
private:
    FFVPacketQueue* pktQueue;   //< 编码后数据包队列，用于传递编码结果
    AVCodecContext* codecCtx;   //< FFmpeg编码上下文，核心编码对象
    FFVEncoderPars* vPars;      //< 编码器参数结构体，存储编码配置
    int64_t lastPts = -1; // 上一帧的PTS，用于处理PTS连续性

    std::mutex mutex; // 互斥锁，保护编码过程中的资源访问（线程安全）
};

#endif // FFVEncoder_H
