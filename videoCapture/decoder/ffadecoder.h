#ifndef FFADECODER_H
#define FFADECODER_H

#include<iostream>
#include<atomic>
#include<mutex>
extern "C"
{
#include<libavformat/avformat.h>
#include<libavutil/samplefmt.h>
#include<libavcodec/avcodec.h>
}

struct FFAudioPars{
    int sampleRate;
    int nbChannels;
    AVRational timeBase;
    enum AVSampleFormat aFormatEnum;
    int sampleSize; // 单个采样点的字节数（由采样格式决定）
};

class FFAFrameQueue;
class FFAResampler;
class FFADecoder
{
public:
    explicit FFADecoder();
    FFADecoder(const FFADecoder&) = delete;
    FFADecoder& operator=(const FFADecoder&) = delete;
    ~FFADecoder();

    /**
     * @brief  核心解码函数
     * @param packet 输入：待解码的音频压缩数据包
     */
    void decode(AVPacket* packet);

    /**
     * @brief  初始化解码器
     * @param stream_  音频流信息
     * @param frmQueue_ 解码后的帧存入该队列
     */
    void init(AVStream* stream_,FFAFrameQueue* frmQueue_);

    /**
      * @brief  刷新解码器缓冲区（seek跳转、清空残留数据时使用）
      */
    void flushDecoder();
    FFAudioPars* getAudioPars();
    int getToalSec(); //获取音频总时长（秒）

    void wakeAllThread();
    void stop();
    void enqueueNull(); //向队列插入空帧（标记流结束）
    void flushQueue(); //清空帧队列
    void close();

    AVCodecContext* getCodecCtx();
    AVStream* getStream();

private:
    void printError(int ret);
    void initAudioPars(AVFrame* frame); //从解码帧中初始化音频参数,frame 解码后的音频原始帧
    void initResampler(); //初始化解码后的音频重采样器
    void printFmt();

private:    
    AVCodecContext* codecCtx = nullptr;  // FFmpeg解码器上下文
    FFAFrameQueue* frmQueue = nullptr;   // 音频帧队列（外部传入）
    AVStream* stream = nullptr;          // 音频流信息
    FFAudioPars* aPars = nullptr;        // 原始解码音频参数
    FFAudioPars* swraPars = nullptr;     // 重采样目标音频参数
    FFAResampler* resampler = nullptr;   // 音频重采样器
    std::atomic<bool>m_stop;             // 原子停止标记，线程安全

    std::mutex mutex;                    // 互斥锁，保护共享资源操作
};


#endif
