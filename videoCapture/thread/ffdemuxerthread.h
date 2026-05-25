#ifndef FFDEMUXERTHREAD_H
#define FFDEMUXERTHREAD_H

#include"ffthread.h"

#include<string>
#include<mutex>
#include<condition_variable>


extern "C"
{
#include"libavformat/avformat.h"
}

class FFDemuxer;
class FFAPacketQueue;
class FFVPacketQueue;
class FFPlayerContext;

class FFDemuxerThread : public FFThread
{
public:
    FFDemuxerThread();
    virtual ~FFDemuxerThread() override;

    void init(FFDemuxer* demuxer_);
    void wakeAllThread();
    void seek(int64_t seekSec);
    void close();

    bool peekStop();
protected:
    virtual void run() override;

private:
    void sendStopEvent();
private:
    FFDemuxer* demuxer = nullptr;               // 解封装器指针，核心解封装操作由该实例完成
    FFPlayerContext* playerCtx = nullptr;      // 播放器上下文指针，关联线程到全局播放器状态
    std::condition_variable cond;              // 条件变量，用于线程间的同步与唤醒
    std::mutex mutex;                          // 互斥锁，配合条件变量使用，保护线程安全
    std::atomic<bool> stopFlag;                // 原子布尔值，标记线程是否需要停止（原子操作避免竞态）
};


#endif // FFDEMUXERTHREAD_H



