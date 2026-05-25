#ifndef FFMUXER_H
#define FFMUXER_H

#include <iostream>
#include <mutex>
#include <thread>
#include <chrono>
extern "C" {
#include <libavformat/avformat.h>
#include<libavcodec/avcodec.h>
#include<libavutil/opt.h>
}

/**
 * @brief FFmpeg 音视频封装器类
 * 功能：将编码后的音频、视频 AVPacket 封装成指定格式（MP4/RTSP等）输出到文件或网络流
 * 支持：1路音频 + 1路视频 混合封装，线程安全
 */
class FFMuxer {
public:
    FFMuxer();
    ~FFMuxer();

    void init(const std::string& url_,std::string const& format_ = "mp4");
    //向封装器添加音频/视频流
    void addStream(AVCodecContext* codecCtx);

    /**
     * @brief 写入一个编码后的数据包（核心封装接口）
     * @param packet 待封装的 AVPacket
     * @return 0成功，-1失败，1已写尾无法写入
     */
    int mux(AVPacket* packet);
    // 写入封装文件头（必须在所有流添加完成后、写数据前调用）
    void writeHeader();
    // 写入封装文件尾（必须在所有数据写完后调用，否则文件损坏）
    void writeTrailer();

    int getAStreamIndex();
    int getVStreamIndex();

    void close();

private:
    //内部初始化：创建 AVFormatContext、打开IO、设置协议参数（RTSP等）
    void initMuxer();
    void printError(int ret);

private:
    // ===================== 基础配置 =====================
    std::string url;        // 输出地址（文件/网络）
    std::string format;     // 封装格式（mp4/rtsp/flv 等）

    // ===================== FFmpeg 核心上下文 =====================
    AVFormatContext* fmtCtx = nullptr;    // 封装格式上下文（核心结构体）
    AVCodecContext* aCodecCtx = nullptr;  // 音频编码器上下文
    AVCodecContext* vCodecCtx = nullptr;  // 视频编码器上下文

    // ===================== 音视频流 =====================
    AVStream* aStream = nullptr;    // 音频流
    AVStream* vStream = nullptr;    // 视频流

    int aStreamIndex = -1;    // 音频流索引
    int vStreamIndex = -1;    // 视频流索引

    // ===================== 状态标记 =====================
    bool headerFlag = false;    // 是否已经写过文件头
    bool trailerFlag = false;   // 是否已经写过文件尾
    bool readyFlag = false;     // 是否准备就绪（音视频流都添加完成）
    int streamCount = 0;        // 已添加的流数量（音频+视频共2个）

    // ===================== 线程安全 =====================
    std::mutex mutex;    // 互斥锁，保证多线程调用安全
};

#endif // FFMUXER_H
