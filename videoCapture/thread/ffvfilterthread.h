#ifndef FFVFilterThread_H
#define FFVFilterThread_H

#include"ffthread.h"
#include"opencv/ffoverlayprocessor.h"
extern "C"{
#include<libavutil/time.h>
}
#include<condition_variable>

class FFVFrameQueue;
class FFVFilter;
class FFFaceDetector;
class FFCapWindow;

class FFVFilterThread : public FFThread
{
public:
    FFVFilterThread();
    virtual ~FFVFilterThread() override;

public:
    void init(FFVFrameQueue* frmQueue1_,FFVFrameQueue* frmQueue2_,FFVFrameQueue* frmQueue3_,FFVFrameQueue* renderFrmQueue_,
              FFVFilter* filter_,FFCapWindow* capWindow_);
    void startEncoder();
    void stopEncoder();

    void openVideoSource(int sourceType);
    void closeVideoSource(int sourceType);

    void setWhiteValue(int value);
    void setSmoothValue(int value);

    void pauseEncoder();
    bool peekStart();
    void wakeAllThread();

protected:
    virtual void run() override;

private:
    /**
     * @brief 执行单帧画面叠加逻辑
     * @param frame 待叠加的AVFrame帧指针（需保证非空）
     * @param type 叠加类型（对应 demuxerType 枚举：SCREEN/CAMERA/VIDEO）
     * @details 获取叠加位置和尺寸，将帧数据交给叠加处理器完成画中画/水印叠加，最后释放输入帧资源
     */
    void overlayFrame(AVFrame* frame,int type);
private:
    FFVFrameQueue* frmQueue1 = nullptr; // 屏幕采集帧队列
    FFVFrameQueue* frmQueue2 = nullptr;  // 摄像头采集帧队列
    FFVFrameQueue* frmQueue3 = nullptr; // 视频文件帧队列
    FFVFrameQueue* renderFrmQueue = nullptr; // 渲染输出帧队列（供渲染模块使用）

    FFVFilter* filter = nullptr; // 滤镜处理实例，负责帧的滤镜效果处理
    FFFaceDetector* faceDetector = nullptr; // 人脸检测实例，用于人脸相关的叠加/特效
    FFCapWindow* capWindow = nullptr; // 采集窗口实例，关联采集窗口的配置/状态
    FFOverlayProcessor* overlayProcessor = nullptr; // 叠加处理器，处理帧的叠加逻辑

    int overlayX,overlayY; // 叠加区域的坐标（X/Y轴）
    int overlayWidth,overlayHeght; // 叠加区域的宽/高

    int64_t overlayPts; // 叠加帧的显示时间戳（Presentation Time Stamp）
    int64_t overlayDts; // 叠加帧的解码时间戳（Decoding Time Stamp）

    bool eofFlag = false; // 视频源EOF（结束）标志位

    std::atomic<bool>encoderFlag; // 编码器运行标志（原子变量，线程安全）
    std::atomic<bool>cameraFlag; // 摄像头源启用标志（原子变量）
    std::atomic<bool>videoFlag; // 视频文件源启用标志（原子变量）
    std::atomic<bool>screenFlag; // 屏幕采集源启用标志（原子变量）
    AVFrame* screenFrame = nullptr; // 屏幕采集帧缓存

    AVFrame* cameraFrame = nullptr; // 摄像头帧缓存1
    AVFrame* cameraFrame2 = nullptr; // 摄像头帧缓存2（备用/处理中）

    AVFrame* lastVideoFrame = nullptr; // 上一帧视频帧缓存（用于补帧/过渡）
    AVFrame* videoFrame = nullptr; // 视频文件帧缓存1
    AVFrame* videoFrame2 = nullptr; // 视频文件帧缓存2（备用/处理中）

    std::vector<int>overlayNumbers; // 叠加编号列表（标记需要叠加的区域/类型）

    size_t cameraCount = 0; // 摄像头帧计数（用于帧率控制/间隔处理）

    std::mutex mutex; // 线程互斥锁，保护共享资源访问
    std::condition_variable cond; // 条件变量，用于线程等待/唤醒

    int64_t lastVideoTime = 0; // 上一帧视频帧的时间戳（用于同步/帧率控制）
    std::atomic<bool>pauseFlag; // 暂停标志（原子变量，线程安全）
    std::atomic<int64_t> pauseTime ; // 暂停时长（原子变量）
    std::atomic<int64_t>lastPauseTime; // 上次暂停的时间戳（原子变量）
};

#endif // FFVFilterThread_H
