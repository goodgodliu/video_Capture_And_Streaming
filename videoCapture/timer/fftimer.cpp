#include"fftimer.h"
#include"queue/ffvframequeue.h"
#include"decoder/ffvdecoder.h"
#include"queue/ffeventqueue.h"
#include"player/ffplayercontext.h"
#include"clock/ffglobalclock.h"
#include"ui/ffcapwindow.h"
#include"render/ffvrender.h"

#define FRMAE_RATE 30

FFTimer::FFTimer()
    :m_stop(false),seekFlag(false),pauseFlag(false),speedFlag(false),speed(1.0f),speedFactor(1.0f)
{
    readyFlag = true;
}
void FFTimer::init(FFVFrameQueue *frmQueue_, FFVRender *vRender_, FFCapWindow *capWindow_)
{
    frmQueue = frmQueue_;
    vRender = vRender_;
    capWindow = capWindow_;
}


void FFTimer::start() {
    //线程停止标记设置为false
    m_stop = false;
    //创建线程 + 绑定线程回调函数并执行
    timerTread = std::thread(&FFTimer::work,this);
}

void FFTimer::wait()
{
    if (timerTread.joinable()){
        // 阻塞等待线程结束，并回收线程资源
        timerTread.join();
        std::cerr<<"timer thread has joined!"<<std::endl;
    }

}

void FFTimer::stop() {
    m_stop = true;
    pauseFlag = false;

    // 唤醒所有等待中的线程
    cond.notify_all();
    pauseCond.notify_all();
}


void FFTimer::pause()
{
    // 读取当前是否处于暂停状态
    bool flag = pauseFlag.load(std::memory_order_acquire);
    // 切换暂停状态：暂停 ↔ 播放/录制
    pauseFlag.store(!flag,std::memory_order_release);
    // 如果原来是暂停状态，现在要恢复播放，就唤醒 1 个等待的线程
    if(flag) {
        pauseCond.notify_one();
    }
}


void FFTimer::close()
{
    seekFlag = false;
    pauseFlag = false;
    speedFlag = false;
    speed = 1.0f;
    speedFactor = 1.0f;
}

void FFTimer::wakeAllThread()
{
    pauseCond.notify_all();
    cond.notify_all();
    // 将就绪标志设为 true，表示可以开始处理下一帧
    readyFlag.store(true,std::memory_order_release);
}

void FFTimer::setSpeed(float speed_)
{
    // 开启倍速播放标志（线程安全）
    speedFlag.store(true,std::memory_order_release);
    speed = speed_;
}

bool FFTimer::peekReadyFlag()
{
    return readyFlag.load(std::memory_order_acquire);
}


void FFTimer::setTimerInterval(std::chrono::milliseconds interval_)
{
    interval = interval_;
}

void FFTimer::setTimerInterval(double interval_)
{
    interval = std::chrono::microseconds(static_cast<int64_t>(interval_));
}

void FFTimer::setTimerInterval(int64_t interval_)
{
    this->interval = std::chrono::microseconds(interval_);
}

/**
 * @brief 播放单帧视频
 * @details 从帧队列取出视频帧，通过Qt信号槽发送到显示窗口
 *          若帧为空则停止定时器
 */
void FFTimer::playVideo()
{

    // 1. 从帧队列取出一帧视频
    AVFrame* frame = frmQueue->dequeue();
    if (frame == nullptr || frame->data[0] == nullptr){
        stop();
        return;
    }

    // 3. 跨线程发送帧给窗口，调用capWindow的sendVideoFrame函数，传入参数为AVFrame*,frame，让UI显示画面
    QMetaObject::invokeMethod(
                capWindow, "sendVideoFrame",
                Qt::QueuedConnection,
                Q_ARG(AVFrame*,frame)
                );

}


FFTimer::~FFTimer() {
    stop();
    close();
}

void FFTimer::work()
{
    while (!m_stop) {
        playVideo();
        // 3. 标记：当前帧处理完毕，未就绪
        readyFlag.store(false,std::memory_order_release);
        //假设为30fps，每播完一帧，就等 33 毫秒再播下一帧 → 刚好 30 帧 / 秒
        double duration = 1e6 / FRMAE_RATE;     // ≈ 33333 微秒
        av_usleep(static_cast<uint>(duration)); // 休眠约 33ms
        // 5. 标记：休眠结束，可以播放下一帧了，定时器设置为就绪
        readyFlag.store(true,std::memory_order_release);

    }
}

//把 FFmpeg 解码出来的 YUV 视频帧数据，拷贝到自己的内存缓冲区yBuf，uBuf，vBuf里保存。
void FFTimer::copyYUV(AVFrame *frame)
{
    //分配内存（创建 3 块缓冲区）
    yBuf = new uint8_t[frame->width * frame->height];
    uBuf = new uint8_t[frame->width * frame->height /4];
    vBuf = new uint8_t[frame->width * frame->height /4];
    //拷贝 Y 数据（亮度）
    for (int i = 0; i < frame->height; i++) {
        memcpy(yBuf + i * frame->width ,
               frame->data[0] + i * frame->linesize[0],
                frame->width);
    }
    //拷贝 u,v 数据（颜色）
    for (int i = 0; i < frame->height / 2; i++) {
        memcpy(uBuf + i * frame->width / 2,
               frame->data[1] + i * frame->linesize[1],
                frame->width / 2);
        memcpy(vBuf + i *  frame->width / 2,
               frame->data[2] + i * frame->linesize[2],
                frame->width / 2);
    }
}


