#ifndef FFMuxerThread_H
#define FFMuxerThread_H

#include"ffthread.h"
#include<mutex>
extern "C"{
#include<libavformat/avformat.h>
}

class FFAPacketQueue;
class FFVPacketQueue;
class FFMuxer;
class FFAEncoder;
class FFVEncoder;
class FFPacket;
class FFCaptureContext;

class FFMuxerThread: public FFThread
{
public:
    FFMuxerThread();
    ~FFMuxerThread() override;

    void init(FFAPacketQueue*aPktQueue_,FFVPacketQueue*vPktQueue_,FFMuxer* muxer_,FFAEncoder* aEncoder_,FFVEncoder* vEncoder_
              ,FFCaptureContext* captureCtx_);

    void close();
    void wakeAllThread();

protected:
    /**
     * @brief 线程入口函数（重写自FFThread）
     * @details 混流线程核心逻辑：循环读取音视频Packet，完成时间基同步，调用FFMuxer进行混流封装，
     *          并定期发送采集进度事件，直到线程停止。
     */
    virtual void run() override;

private:
    /**
     * @brief 发送采集进度事件
     * @param seconds 当前采集的时间进度（单位：秒）
     * @details 基于采集上下文（captureCtx）发送进度事件，控制进度更新频率（避免频繁触发）
     */
    void sendCaptureProcessEvent(double seconds);

private:
    // ******** 成员变量 ********
    FFAPacketQueue*aPktQueue = nullptr;  // 音频Packet队列（待混流的音频数据包）
    FFVPacketQueue*vPktQueue = nullptr;  // 视频Packet队列（待混流的视频数据包）

    FFMuxer* muxer = nullptr;            // 混流封装器（核心：将音视频包封装为MP4/FLV等格式）

    FFVEncoder* vEncoder = nullptr;      // 视频编码器（用于获取视频时间基、编码参数等）
    FFAEncoder* aEncoder = nullptr;      // 音频编码器（用于获取音频时间基、编码参数等）

    AVRational vTimeBase;                // 视频时间基（用于音视频时间戳同步）
    AVRational aTimeBase;                // 音频时间基（用于音视频时间戳同步）

    std::mutex mutex;                    // 线程互斥锁（保护多线程访问的成员变量，如进度时间）

    double lastProcessTime = 0;          // 上一次发送进度事件的时间（单位：秒），用于节流控制

    FFCaptureContext* captureCtx = nullptr;  // 采集上下文（管理采集状态、事件回调等）
};

#endif // FFMuxerThread_H
