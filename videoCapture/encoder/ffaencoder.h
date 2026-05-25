#ifndef FFAENCODER_H
#define FFAENCODER_H

#include<vector>
#include<mutex>

extern "C"
{
#include<libavformat/avformat.h>
#include<libavcodec/avcodec.h>
}

class FFAPacketQueue;

struct FFAEncoderPars{
    int sampleRate;
    int nbChannel;
    int biteRate;
    enum AVSampleFormat audioFmt;
};

/**
 * @brief 待编码的音频帧缓存结构体
 * @details 用于暂存未完成编码的音频数据，解决输入数据长度与编码器要求不匹配的问题
 */
struct PendingFrame {
    std::vector<uint8_t> data[8]; ///< 音频数据缓冲区，对应AVFrame的data/extended_data，最多支持8个通道
    int samples = 0;              ///< 当前缓存的音频采样数（每通道）
    int64_t next_pts = 0;         ///< 下一个帧的PTS（时间戳，单位：time_base）
};


class FFAEncoder
{


public:
    FFAEncoder();
    ~FFAEncoder();

    void init(FFAPacketQueue* pktQueue_);
    void close();
    void wakeAllThread();

    int encode(AVFrame* frame,int streamIndex,int64_t pts,AVRational timeBase);

    FFAEncoderPars* getEncoderPars();
    AVCodecContext* getCodecCtx();

    void initAudio(AVFrame* frame);
private:
    void printError(int ret);
    AVFrame *createFrameFromPending();
    void clearPendingFrame();

private:
    FFAPacketQueue* pktQueue;    ///< 编码后数据包的输出队列指针
    AVCodecContext* codecCtx;    ///< FFmpeg编码器上下文（核心对象，管理编码状态）
    FFAEncoderPars* aPars;       ///< 音频编码器参数结构体指针

    std::mutex mutex;            ///< 互斥锁，保护PendingFrame的线程安全访问
    PendingFrame pendingFrame;   ///< 待编码的音频帧缓存，解决数据长度不匹配问题

};

#endif // FFAENCODER_H
