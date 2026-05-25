#ifndef FFVDECODER_H
#define FFVDECODER_H


#include<iostream>
extern "C"
{
#include<libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/cpu.h>
#include<libavutil/hwcontext.h>
}
#include<atomic>
#include<mutex>

class FFVFrameQueue;
class FFVResampler;

/**
 * @brief 视频参数结构体
 * 存储视频的核心参数信息，用于传递和保存视频解码后的格式/尺寸/时间基准等信息
 */
struct FFVideoPars{
    int width;
    int height;
    AVRational frameRate;
    AVPixelFormat pixFmtEnum;
    AVRational timeBase;
};

class FFVDecoder
{
public:
    explicit FFVDecoder();
    /**
     * @brief 禁用拷贝构造和赋值运算符
     * 解码器持有资源，不允许拷贝，避免重复释放/冲突
     */
    FFVDecoder(const FFVDecoder&) = delete;
    FFVDecoder& operator=(const FFVDecoder&) = delete;
    ~FFVDecoder();

    void decode(AVPacket* packet);
    void init(AVStream *stream_,FFVFrameQueue *frmQueue_);
    void flushDecoder(); //explicit
    int getTotalSec();
    FFVideoPars* getVideoPars(); //获取重采样转换后的视频参数（最终用于渲染/推流）

    AVCodecContext *getCodecCtx();
    AVStream *getStream();

    void enqueueNull();

    void wakeAllThread();
    void stop();
    void flushQueue();
    void close();
private:
    void initResampler();
    void initVideoPars(AVFrame* frame);
    void printError(int ret);

private:    
    // FFmpeg 核心解码上下文
    AVCodecContext* codecCtx = nullptr;

    // 视频流（包含编码信息、时长、分辨率等）
    AVStream* stream = nullptr;

    // 解码后的视频帧存入这个队列
    FFVFrameQueue* frmQueue = nullptr;

    // 原始解码视频参数
    FFVideoPars* vPars = nullptr;

    // 格式转换后的目标视频参数
    FFVideoPars* swsvPars = nullptr;

    // 视频格式转换器（YUV 格式/尺寸转换）
    FFVResampler* resampler = nullptr;

    // 硬解码标记：true = 使用硬件解码（NVIDIA/Intel 硬解）
    bool hardDecodeFlag = false;

    // 线程安全的停止标记
    std::atomic<bool> m_stop;

    // 互斥锁：保护多线程操作
    std::mutex mutex;
};


#endif
