#ifndef FFBEAUTYEVENT_H
#define FFBEAUTYEVENT_H

#include"ffevent.h"
//FFBeautyEvent核心职责是将美颜的 “磨皮（smooth）” 和 “美白（white）” 参数传递给视频滤镜线程
class FFBeautyEvent : public FFEvent
{
public:
    FFBeautyEvent(FFCaptureContext* captureCtx,int smoothValue_,int whiteValue_);

    virtual void work() override;
private:

    int smoothValue;
    int whiteValue;

};

#endif // FFBEAUTYEVENT_H
