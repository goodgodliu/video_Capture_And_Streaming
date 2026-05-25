#ifndef FFAFilter_H
#define FFAFilter_H

#include<iostream>
#include<thread>
#include<sstream>
#include<mutex>

extern "C"{
#include"libavformat/avformat.h"
#include"libavfilter/avfilter.h"
#include <libavutil/opt.h>
#include <libavfilter/buffersink.h>
#include <libavfilter/buffersrc.h>
#include<libavutil/time.h>
#include<libavcodec/avcodec.h>
}

//混音保持一致48kHz FLTP
#define FF_SAMPLE_RATE 48000
#define FF_SAMPLE_FMT AV_SAMPLE_FMT_FLTP

class FFAFrameQueue;
class FFADecoder;

class FFAFilter{
public:
    FFAFilter();
    ~FFAFilter();

    /**
     * @brief 初始化滤镜模块
     * @param encoderFrmQueue_ 编码帧队列，处理后的音频送入这里
     * @param aDecoder1_ 音频解码器1（如系统音频）
     * @param aDecoder2_ 音频解码器2（如麦克风）
     */
    void init(FFAFrameQueue *encoderFrmQueue_,FFADecoder* aDecoder1_,FFADecoder* aDecoder2_);

    /**
     * @brief 发送两路音频帧进行混音 + 音量处理
     * @param frame1 系统音频帧
     * @param frame2 麦克风音频帧
     * @param start 录制开始时间
     * @param pauseTime 暂停时长（用于时间戳校正）
     * @return 状态码
     */
    int sendFilter(AVFrame* frame1, AVFrame* frame2,int64_t start,int64_t pauseTime);

    // 获取音频时间基
    AVRational getTimeBase();
    // 获取媒体类型（音频）
    enum AVMediaType getMediaType();

    // 设置系统音频音量（0~1 以上放大）
    void setAudioVolume(double value);
    // 设置麦克风音量
    void setMicrophoneVolume(double value);
    // 同时设置两路音量
    void setVolume(double value1,double value2);

    //直接发送音频帧（不经过滤镜）
    void sendFrame(AVFrame* frame,int64_t start,int64_t pauseTime);
    /**
     * @brief 单路音频处理（不混音，只音量）
     * @param type 0=系统音 1=麦克风
     */
    void sendSingleFilter(AVFrame*frame,int64_t start,int64_t pauseTime,int type);
private:
    //初始化混音滤镜图（两路音频）
    void initFilter(AVCodecContext* codecCtx1_,AVCodecContext* codecCtx2_,AVStream* stream1_,AVStream* stream2_);
    void printError(int ret);

    //链接两个滤镜节点
    void linkFilters(AVFilterContext *src, int srcPad, AVFilterContext *dst, int dstPad);
    //创建一个滤镜（通用方法）
    AVFilterContext *createFilter(AVFilterGraph* filterGraph,const AVFilter *filter, const char *name, const char *filterArgs);
    //创建音频输出滤镜（buffersink）
    void createBufferSinkFilter(AVFilterGraph* filterGraph,AVFilterContext **ctx,const char *name);
    //创建音频降噪滤镜（afftdn）
    void createAfftdnFilter(AVFilterGraph* filterGraph);
    //创建混音滤镜（amix）
    void createAmixFilter(AVFilterGraph* filterGraph);
    //创建音频输入滤镜（abuffer）
    void createBufferFilter(AVFilterGraph* filterGraph,AVFilterContext **ctx, AVCodecContext *codecCtx, AVStream *stream, const char *name);
    //创建音量滤镜
    void createVolumeFilter(AVFilterGraph* filterGraph,AVFilterContext **ctx, double gain, const char *name);

    /**
     * @brief 初始化单路音频滤镜
     * @param type 0=系统音 1=麦克风
     */
    void initSingleFilter(AVCodecContext* codecCtx,AVStream* stream,int type);
    //销毁滤镜图，释放内存
    void destroyFilterGraph(AVFilterGraph* filterGraph);
private:
    // 编码帧队列：处理后的音频交给编码器
    FFAFrameQueue* encoderFrmQueue = nullptr;

    // 两路音频解码器
    FFADecoder* aDecoder1 = nullptr;  // 系统音频
    FFADecoder* aDecoder2 = nullptr;  // 麦克风

    // 两路编码器上下文
    AVCodecContext* codecCtx1 = nullptr;
    AVCodecContext* codecCtx2 = nullptr;

    // 两路音频流
    AVStream* stream1 = nullptr;
    AVStream* stream2 = nullptr;

    // ------------------- 混音滤镜图结构 -------------------
    AVFilterGraph* filterGraph = nullptr;         // 混音滤镜总图
    AVFilterContext* bufferCtx1 = nullptr;        // 输入1
    AVFilterContext* bufferCtx2 = nullptr;        // 输入2
    AVFilterContext* bufferSinkCtx = nullptr;     // 输出
    AVFilterContext* scaleCtx = nullptr;          // 格式转换
    AVFilterContext* amixCtx = nullptr;           // 混音滤镜
    AVFilterContext* afftdnCtx = nullptr;          // 降噪滤镜
    AVFilterContext* volumeCtx1 = nullptr;         // 音量1
    AVFilterContext* volumeCtx2 = nullptr;         // 音量2

    // 线程锁：保护音量、滤镜操作多线程安全
    std::mutex mutex;

    // 音量默认 1.0（原始音量）
    double audioVolume = 1.0;         // 系统音频音量
    double microphoneVolume = 1.0;     // 麦克风音量

    // ------------------- 单路滤镜（不混音） -------------------
    // 0=系统音 1=麦克风 AUDIO = 0 ,MICROPHONE = 1;
    AVFilterGraph* singleFilterGraph[2] = {nullptr, nullptr};    // 滤镜图
    AVFilterContext* singleBufferCtx[2] = {nullptr,nullptr};     // 输入
    AVFilterContext* singleBufferSinkCtx[2] = {nullptr,nullptr}; // 输出
    AVFilterContext* singleVolumeCtx[2] = {nullptr, nullptr};    // 音量



};

#endif // FFAFilter_H
