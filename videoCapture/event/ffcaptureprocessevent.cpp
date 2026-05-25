#include "ffcaptureprocessevent.h"

// 构造函数：初始化父类 + 保存进度时间
FFCaptureProcessEvent::FFCaptureProcessEvent(FFCaptureContext *captureCtx,int64_t millseconds_)
    :FFEvent (captureCtx)
{
    millseconds = millseconds_;
}

void FFCaptureProcessEvent::work()
{
    QMetaObject::invokeMethod(capWindow,"setCaptureProcessTime",Qt::QueuedConnection,Q_ARG(int64_t,millseconds));
}


