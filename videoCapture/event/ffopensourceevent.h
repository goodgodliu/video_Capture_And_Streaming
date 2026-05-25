#ifndef FFOPENVSOURCEEVENT_H
#define FFOPENVSOURCEEVENT_H

#include"ffevent.h"

/**
 * @class FFOpenSourceEvent
 * @brief 音视频源打开事件类
 * @details 负责处理音视频源的打开逻辑，包括解复用器（demuxer）、解码器（decoder）的初始化，
 *          以及对应工作线程、数据包队列、帧队列的启动，支持音频、麦克风、视频等不同类型的源。
 * @extends FFEvent 事件基类，继承其核心事件调度能力
 */
class FFOpenSourceEvent : public FFEvent
{
public:
    FFOpenSourceEvent(FFCaptureContext* captureCtx,enum FFCaptureContextType::demuxerType sourceType_,
                       std::string const& url_,std::string const& format_);
    virtual void work() override;
    void init();
    void start();

private:
    std::string url;        ///< 源的URL/路径/设备名，标识要打开的音视频源地址
    std::string format;     ///< 源的格式（如指定设备格式、协议类型），为空时自动探测格式

    int sourceType;         ///< 源类型（对应 FFCaptureContextType::demuxerType 枚举的整数值）
    int index;              ///< 源的索引值（用于区分多个同类型源，对应全局的解复用器/解码器数组下标）
};

#endif // FFOPENVSOURCEEVENT_H
