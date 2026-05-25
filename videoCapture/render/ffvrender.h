#ifndef FFVRENDER_H
#define FFVRENDER_H

#include<chrono>
#include<atomic>
extern "C"{
#include"libavformat/avformat.h"
}

class FFTimer;
class FFVFrameQueue;
class FFPlayerContext;
class FFCapWindow;

// 核心渲染类
class FFVRender
{
public:
    FFVRender();
    ~FFVRender();

    void init(FFVFrameQueue* frmQueue_,FFCapWindow* capWindow_);
    void start();
    void stop();
    void pause();
    void wait();
    void close();
    void setSpeed(float speed);

    void wakeAllThread();
    bool peekReadyFlag();
private:
    // 私有初始化方法：创建并初始化音视频同步定时器
    void initTimer();

private:    
    // 视频帧队列指针：从队列中获取待渲染的视频帧
    FFVFrameQueue* frmQueue = nullptr;

    FFTimer* timer = nullptr;        // 定时器指针：用于音视频同步、时间控制
    FFCapWindow* capWindow = nullptr;// 窗口指针：用于将视频帧渲染到显示窗口
};

#endif // FFVRENDER_H
