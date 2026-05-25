#ifndef FFSTARTEVENT_H
#define FFSTARTEVENT_H

#include "ffevent.h"

using namespace FFCaptureContextType;
class FFStartEvent : public FFEvent
{
public:
    FFStartEvent(FFCaptureContext* captureCtx,std::string const&url_,std::string const& format_);

    virtual void work()override;

private:
    //初始化编码器、复用器相关组件
    void initEncoder();
    //启动音视频数据队列
    void startQueue();
    //启动编码线程与复用（混流）线程
    void startEncoder();
private:

    std::string url;
    std::string format;
};

#endif // FFSTARTEVENT_H
