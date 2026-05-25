#ifndef FFCLOSESOURCEEVENT_H
#define FFCLOSESOURCEEVENT_H

#include"ffevent.h"

/**
 * @class FFCloseSourceEvent
 * @brief 关闭音视频源事件类
 * @details 该类继承自FFEvent事件基类，用于处理音视频采集过程中关闭指定类型源的逻辑，
 *          包括停止解复用线程、解码线程，清空数据包/帧队列，设置关闭标志等操作
 */
class FFCloseSourceEvent : public FFEvent
{
public:
    FFCloseSourceEvent(FFCaptureContext* captureCtx,enum FFCaptureContextType::demuxerType sourceType_);

    virtual void work() override;

private:
    void close();
private:

    int sourceType; //用于区分当前要关闭的是音频、麦克风还是视频源
    int index; //源索引标识，记录音频源/视频源的索引号
};

#endif // FFCLOSESOURCEEVENT_H
