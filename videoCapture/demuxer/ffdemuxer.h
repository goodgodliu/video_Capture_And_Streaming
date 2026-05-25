#ifndef FFDEMUXER_H
#define FFDEMUXER_H

#include<string>
#include<iostream>
#include<atomic>
#include<mutex>

extern "C" {
#include <libavformat/avformat.h>
#include<libavutil/cpu.h>
#include<libavdevice/avdevice.h>
#include<libavutil/time.h>
}

class FFVPacketQueue;
class FFAPacketQueue;

/**
 * @class FFDemuxer
 * @brief 基于FFmpeg的解封装器类
 * @details 负责音视频流的解封装（Demux），将封装格式（如MP4、FLV、RTSP等）中的音视频数据
 *          解析为AVPacket，并分别放入音频/视频包队列中，供后续解码模块使用
 */
class FFDemuxer {
public:
    explicit FFDemuxer();
    FFDemuxer(const FFDemuxer&) = delete;
    FFDemuxer& operator=(const FFDemuxer&) = delete;
    ~FFDemuxer();

    void init(std::string const& url_,std::string const&format_,FFAPacketQueue* aPktQueue_,FFVPacketQueue* vPktQueue_,int type);
    int demux();
    AVStream* getAStream();
    AVStream* getVStream();
    void wakeAllThread();
    void close();
    void initDemuxer(); // 内部初始化：打开流、查找流信息
    int getType();
private:
    void printError(int ret);
private:

    std::string url;                // 媒体地址（文件/RTSP/设备名）
    std::string format;             // 指定输入格式（如rtsp、dshow）

    AVFormatContext* fmtCtx = nullptr;    // FFmpeg 解封装上下文
    AVDictionary* opts = nullptr;         // FFmpeg 打开参数
    AVStream* aStream = nullptr;          // 音频流
    AVStream* vStream = nullptr;          // 视频流

    FFAPacketQueue* aPktQueue = nullptr;   // 音频包队列指针
    FFVPacketQueue* vPktQueue = nullptr;   // 视频包队列指针

    AVRational aTimeBase;         // 音频时间基
    AVRational vTimeBase;         // 视频时间基

    const AVInputFormat* inputFmt = nullptr;  // 输入格式
    int type;                     // 解封装类型（自定义：视频/音频/设备）
    bool offsetFlag = false;      // 时间戳偏移标记

    std::mutex mutex;             // 线程安全锁
    bool stopFlag = false;        // 停止解封装标记
};

#endif // FF_DEMUXER_H
