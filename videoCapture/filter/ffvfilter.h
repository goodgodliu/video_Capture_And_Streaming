#ifndef FFVFilter_H
#define FFVFilter_H

#include<iostream>
#include<thread>
#include<mutex>
#include<atomic>

extern "C"{
#include"libavformat/avformat.h"
#include<libavcodec/avcodec.h>
#include"libavfilter/avfilter.h"
#include <libavutil/opt.h>
#include <libavfilter/buffersink.h>
#include <libavfilter/buffersrc.h>
#include<libavutil/avutil.h>
}

class FFVFrameQueue;
class FFVDecoder;

class FFVFilter{
public:
    FFVFilter();
    ~FFVFilter();

    void init(FFVFrameQueue *encoderFrmQueue_,FFVDecoder* vDecoder1_,FFVDecoder* vDecoder2_);
    int sendFilter(AVFrame* frame1, AVFrame* frame2);

    AVRational getFrameRate();
    AVRational getTimeBase();
    enum AVMediaType getMediaType();
    void setOverlayPos(int x,int y,int w,int h);
    //视频帧直接送入编码器队列，不做任何滤镜处理，直通发送！
    void sendEncodeFrame(AVFrame* frame);
private:
     // 初始化FFmpeg滤镜图，创建滤镜链路
    void initFilter(AVCodecContext* codecCtx1_,AVCodecContext* codecCtx2_,AVStream* stream1_,AVStream* stream2_);
    void printError(int ret);

private:
    // 创建滤镜输入源（buffer滤镜）
    void createBufferFilter(AVFilterContext **ctx, AVCodecContext *codecCtx, AVStream *stream, const char *name);
    // 链接两个滤镜节点
    void linkFilters(AVFilterContext *src, int srcPad, AVFilterContext *dst, int dstPad);
    // 创建滤镜输出端（buffersink滤镜）
    void createBufferSinkFilter();
    // 获取画中画位置与尺寸（内部调用）
    void getOverlayPos(int* x,int *y,int* w,int *h);

private:
//    FFVFrameQueue* frmQueue = nullptr;

    FFVFrameQueue* encoderFrmQueue = nullptr;    // 滤镜输出的编码帧队列指针
    FFVDecoder* vDecoder1 = nullptr;             // 第一路视频解码器
    FFVDecoder* vDecoder2 = nullptr;             // 第二路视频解码器

    AVCodecContext* codecCtx1 = nullptr;        // 第一路编码器上下文
    AVCodecContext* codecCtx2 = nullptr;        // 第二路编码器上下文

    AVStream* stream1 = nullptr;                // 第一路视频流
    AVStream* stream2 = nullptr;                // 第二路视频流

    AVFilterGraph* filterGraph = nullptr;           // FFmpeg滤镜图
    AVFilterContext* bufferCtx1 = nullptr;         // 第一路输入缓冲区滤镜
    AVFilterContext* bufferCtx2 = nullptr;         // 第二路输入缓冲区滤镜
    AVFilterContext* bufferSinkCtx = nullptr;      // 滤镜输出缓冲区
    AVFilterContext* scaleCtx = nullptr;           // 视频缩放滤镜
    AVFilterContext* overlayCtx = nullptr;         // 视频叠加滤镜

    int overlayX,overlayY;    // 画中画左上角坐标
    int overlayW,overlayH;    // 画中画宽高

    std::mutex filterMutex;   // 互斥锁，保证多线程安全操作
};

#endif // FFVFilter_H
