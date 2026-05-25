#include "ffvfilterthread.h"
#include"queue/ffvframequeue.h"
#include"filter/ffvfilter.h"
#include"opencv/fffacedetector.h"
#include"ui/ffcapwindow.h"
#include"capture/ffcapturecontext.h"
#include"clock/ffglobalclock.h"
using namespace FFCaptureContextType;
FFVFilterThread::FFVFilterThread()
{
    overlayX = overlayY = 0;
    overlayWidth = overlayHeght = 400;
    // 叠加帧的显示时间戳 PTS 初始化为 0
    overlayPts = 0;
    // 叠加帧的解码时间戳 DTS 初始化为 0
    overlayDts = 0;
    // 编码器运行标志 → 默认 false（未启动）
    encoderFlag.store(false);

    //for test
    cameraFlag.store(false);
    videoFlag.store(false);
    screenFlag.store(false);
    pauseFlag.store(false);

    pauseTime = 0;
    lastPauseTime= 0;
}

FFVFilterThread::~FFVFilterThread()
{
    if(faceDetector){
        delete faceDetector;
        faceDetector = nullptr;
    }
    if(overlayProcessor){
        delete overlayProcessor;
        overlayProcessor = nullptr;
    }
    if(cameraFrame){
        av_frame_unref(cameraFrame);
        av_frame_free(&cameraFrame);
    }
    if(cameraFrame2){
        av_frame_unref(cameraFrame2);
        av_frame_free(&cameraFrame2);
    }
    if(lastVideoFrame){
        av_frame_unref(lastVideoFrame);
        av_frame_free(&lastVideoFrame);
    }
    if(videoFrame){
        av_frame_unref(videoFrame);
        av_frame_free(&videoFrame);
    }
    if(screenFrame){
        av_frame_unref(screenFrame);
        av_frame_free(&screenFrame);
    }

}

/**
 * @brief 初始化线程核心依赖资源
 * @param frmQueue1_ 屏幕采集帧队列指针
 * @param frmQueue2_ 摄像头采集帧队列指针
 * @param frmQueue3_ 视频文件帧队列指针
 * @param renderFrmQueue_ 渲染输出帧队列指针（供渲染模块使用）
 * @param filter_ 滤镜处理实例指针，负责帧的滤镜效果处理
 * @param capWindow_ 采集窗口实例指针，关联采集窗口配置/状态
 * @details 创建并初始化人脸检测器、叠加处理器，绑定各帧队列和核心处理实例
 */
void FFVFilterThread::init(FFVFrameQueue *frmQueue1_, FFVFrameQueue* frmQueue2_,FFVFrameQueue* frmQueue3_,FFVFrameQueue* renderFrmQueue_,
                           FFVFilter *filter_,FFCapWindow* capWindow_)
{
    frmQueue1 = frmQueue1_; // 屏幕帧队列
    frmQueue2 = frmQueue2_; // 摄像头帧队列
    frmQueue3 = frmQueue3_; // 视频文件帧队列
    renderFrmQueue = renderFrmQueue_; // 渲染输出队列

    filter = filter_;  // 滤镜处理器
    capWindow = capWindow_; // 采集窗口

    // 新建人脸检测器实例
    faceDetector = new FFFaceDetector();
    // 调用人脸检测器初始化（加载模型、初始化算法）
    faceDetector->init();

    // 新建画面叠加处理器实例（用于图层叠加）
    overlayProcessor = new FFOverlayProcessor();
    overlayProcessor->init();
}

void FFVFilterThread::startEncoder()
{
    std::lock_guard<std::mutex> lock(mutex); // 确保与 run() 中的锁一致
    // 2. 设置原子标志：编码器 设置为 启动状态（true）
    encoderFlag.store(true);
    // 3. 唤醒等待中的线程：通知 run() 循环可以继续执行了
    cond.notify_one();
}

/**
 * @brief 停止编码器（终止视频处理线程的工作循环）
 * @details 关闭运行标志、重置暂停状态，唤醒线程使其退出 run() 循环
 */
void FFVFilterThread::stopEncoder()
{
    std::lock_guard<std::mutex> lock(mutex); // 确保与 run() 中的锁一致
    // 2. 关闭编码器运行标志：设置为 false，线程循环会据此退出
    encoderFlag.store(false);
    // 3. 关闭暂停标志：强制退出暂停状态
    pauseFlag.store(false);
    // 4. 重置累计暂停时长，清空历史暂停计时
    pauseTime = 0;
    // 5. 重置上一次暂停的时间戳
    lastPauseTime = 0;
    cond.notify_one();
}

// 打开指定类型的视频源
void FFVFilterThread::openVideoSource(int sourceType)
{
    std::lock_guard<std::mutex>lock(mutex);

    //    std::cerr << "open Video Source" << std::endl;
    enum demuxerType type = static_cast<demuxerType>(sourceType);
    switch (type) {
    // 屏幕共享/采集源
    case SCREEN:
        // 打开屏幕源标志：告诉线程可以读取屏幕画面
        screenFlag.store(true);
        break;
    // 摄像头源
    case CAMERA:
        // 打开摄像头标志：告诉线程可以读取摄像头画面
        cameraFlag.store(true);
        break;
    // 视频文件源
    case VIDEO:
        // 打开视频文件源标志
        videoFlag.store(true);
        // 重置视频结束标志：表示视频未结束，可以正常播放
        eofFlag = false;
        // 重置视频播放时间戳：从头开始播放
        lastVideoTime = 0;
        break;
    default:
        break;
    }

    // 唤醒线程：通知线程"有新的视频源打开了，快去处理"
    cond.notify_one();
}

// 关闭指定类型的视频源
void FFVFilterThread::closeVideoSource(int sourceType)
{
    std::lock_guard<std::mutex>lock(mutex);
    // 2. 类型转换：将传入的int转为枚举类型，便于switch判断
    enum demuxerType type = static_cast<demuxerType>(sourceType);

    switch (type) {
    // 屏幕共享/采集源
    case SCREEN:
        // 设置屏幕源标志 = 关闭
        screenFlag.store(false);
        break;
    // 摄像头源
    case CAMERA:
        // 设置摄像头源标志 = 关闭
        cameraFlag.store(false);
        break;
    // 视频文件源
    case VIDEO:
        // 设置视频文件源标志 = 关闭
        videoFlag.store(false);
        // 重置视频结束标志
        eofFlag = false;
        // 重置视频播放时间戳（下次从头播放）
        lastVideoTime = 0;
        break;

    default:
        break;
    }

    cond.notify_one();
}

// 设置人脸美颜参数值
void FFVFilterThread::setWhiteValue(int value)
{
    if(faceDetector){
        faceDetector->setWhiteValue(value);
    }
}

// 设置人脸磨皮参数值
void FFVFilterThread::setSmoothValue(int value)
{
    if(faceDetector){
        faceDetector->setSmoothValue(value);
    }
}

/**
 * @brief 编码器暂停/恢复 切换函数（开关功能）
 * @details 用于视频时间同步：暂停时记录暂停开始时间，恢复时累计总暂停时长
 */
void FFVFilterThread::pauseEncoder()
{
    std::lock_guard<std::mutex>lock(mutex);
    // 2. 判断当前是否【已经处于暂停状态】
    if(pauseFlag.load()){
        // 计算本次暂停持续了多久：当前时间 - 暂停开始时间
        // 并累加到【总暂停时长】中（用于视频时间戳校正）
        pauseTime +=  av_gettime_relative() - lastPauseTime;
        // 设置暂停标志为 false：表示恢复运行
        pauseFlag.store(false);
    }
    //当前是运行状态 → 执行【暂停】操作
    else{
        // 设置暂停标志为 true：表示暂停
        pauseFlag.store(true);
        // 记录【暂停开始的时间点】（用于恢复时计算本次暂停时长）
        lastPauseTime = av_gettime_relative();
    }
}

//查询编码器是否已经启动
bool FFVFilterThread::peekStart()
{
    return encoderFlag.load();
}

//唤醒所有与视频处理相关的队列线程
void FFVFilterThread::wakeAllThread()
{
    if(frmQueue1){
        frmQueue1->wakeAllThread();
    }

    if(frmQueue2){
        frmQueue2->wakeAllThread();
    }

    if(frmQueue3){
        frmQueue3->wakeAllThread();
    }

    if(renderFrmQueue){
        renderFrmQueue->wakeAllThread();
    }
}

void FFVFilterThread::run()
{
    while(!m_stop){
        // 读取各路开关状态（原子变量，多线程安全）
        bool hasVideo = videoFlag.load();
        bool hasScreen = screenFlag.load();
        bool hasCamera = cameraFlag.load();
        bool hasEncoder = encoderFlag.load();
        bool hasPause = pauseFlag.load();

        //如果没有任何画面源启动，线程睡 100ms后进入下一循环
        if(!hasVideo && !hasScreen && !hasCamera && !hasEncoder){
            std::unique_lock<std::mutex> lock(mutex);
            cond.wait_for(lock,std::chrono::milliseconds(100));
            continue;
        }

        //        std::cout << "video pause: "<<hasPause << std::endl;
        //记录当前时间（用于计算帧率、时间戳）
        auto start = av_gettime_relative();

        // 渲染帧， 处理【视频文件】画面（控制 33ms 一帧 ≈ 30 帧）
        if(hasVideo){
            if(!eofFlag){
                // 【第一次播放视频】：初始化逻辑
                if(lastVideoTime == 0){
                    //记录当前时间
                    lastVideoTime = av_gettime_relative();
                    // 从队列取一帧
                    videoFrame = frmQueue3->dequeue();
                    if(videoFrame== nullptr || videoFrame->data[0] == nullptr){
                        eofFlag = true; //视频结束
                        continue;
                    }

                    // 发送画面给UI窗口显示
                    QMetaObject::invokeMethod(capWindow, "sendVideoFrame",
                                              Qt::QueuedConnection,
                                              Q_ARG(AVFrame*, av_frame_clone(videoFrame)));

                    // 如果上一帧视频画面存在（不为空）
                    if(lastVideoFrame){
                        av_frame_unref(lastVideoFrame);
                        av_frame_free(&lastVideoFrame);
                    }
                    // 保存当前帧为“上一帧”，用于后续画面叠加
                    lastVideoFrame = videoFrame;
                }
                // 并非第一次播放。进入正常播放流程：按固定帧率播放视频
                else{
                    int64_t currentVideoTime = av_gettime_relative();
                    // 2. 判断：距离上一帧播放时间 是否 ≥ 33ms 保证视频匀速播放
                    if(currentVideoTime - lastVideoTime >= 33000){ //33ms
                        videoFrame = frmQueue3->dequeue();
                        if(videoFrame== nullptr || videoFrame->data[0] == nullptr){
                            eofFlag = true; //视频结束
                            continue;
                        }

                        QMetaObject::invokeMethod(capWindow, "sendVideoFrame",
                                                  Qt::QueuedConnection,
                                                  Q_ARG(AVFrame*, av_frame_clone(videoFrame)));
                        // 如果上一帧视频画面存在（不为空）
                        if(lastVideoFrame){
                            av_frame_unref(lastVideoFrame);
                            av_frame_free(&lastVideoFrame);
                        }
                        // 保存当前帧，用于叠加
                        lastVideoFrame = videoFrame;

                        // 更新上一帧的播放时间，用于下一次帧率控制
                        lastVideoTime = currentVideoTime;
                    }
                }

            }
        }

        // 如果【开启了屏幕采集源】
        if (hasScreen) {
            screenFrame = frmQueue1->dequeue();
            // 如果取到了有效的画面（不为空）
            if(screenFrame != nullptr){
                // 把屏幕画面发送给 UI 界面显示
                // Qt 跨线程安全发送，av_frame_clone 复制一份画面，防止原帧被意外释放
                QMetaObject::invokeMethod(capWindow, "sendScreenFrame",
                                          Qt::QueuedConnection,
                                          Q_ARG(AVFrame*, av_frame_clone(screenFrame)));
            }
        }

        if (hasCamera) {
            // 1. 从摄像头帧队列取出一帧原始画面
            cameraFrame = frmQueue2->dequeue();
            // 2. 判断是否成功取到画面（不为空才处理）
            if(cameraFrame != nullptr){
                // 3. 人脸检测 + 美颜处理
                cameraFrame2 = faceDetector->detectFace(cameraFrame);
                QMetaObject::invokeMethod(capWindow, "sendCameraFrame",
                                          Qt::QueuedConnection,
                                          Q_ARG(AVFrame*, av_frame_clone(cameraFrame2)));
            }
        }

        // 叠加顺序:倒序
        // 1 从UI界面获取【需要叠加的画面类型列表】
        // 例如：[CAMERA, SCREEN] 代表先叠加摄像头，再叠加屏幕
        overlayNumbers = capWindow->getOverlayNumbers();
        // 2. 倒序遍历叠加列表（关键：保证层级正确，后叠加的在顶层）
        for(auto iter = overlayNumbers.rbegin(); iter != overlayNumbers.rend(); ++iter){
            // 取出当前要叠加的画面类型（CAMERA/SCREEN/VIDEO）分别是(0/1/2)
            int type = *iter;
            // 如果类型是-1，代表无效，跳过
            if(type == -1) continue;

            // ====================== 根据类型叠加对应画面 ======================
            // 叠加【摄像头】画面
            if(type == CAMERA && cameraFrame2 && hasCamera){
                // 复制美颜后的摄像头帧，交给叠加函数绘制到背景上
                overlayFrame(av_frame_clone(cameraFrame2), type);
                // 释放复制出来的帧，防止内存泄漏
                av_frame_free(&cameraFrame2);
            }
            // 叠加【屏幕】画面
            else if(type == SCREEN && screenFrame && hasScreen){
                overlayFrame(av_frame_clone(screenFrame), type);
                av_frame_free(&screenFrame);
            }
            // 叠加【视频文件】画面
            else if(type == VIDEO && lastVideoFrame && hasVideo){
                videoFrame2 = av_frame_clone(lastVideoFrame);
                overlayFrame(av_frame_clone(videoFrame2), type);
                av_frame_free(&videoFrame2);
            }
        }

        // 编码帧
        if(hasEncoder && !hasPause){
            std::lock_guard<std::mutex>lock(mutex);
             // 1. 从叠加处理器进行格式转换，从而拿到最终合成好的画面
            AVFrame* encodeFrame = overlayProcessor->getOverlayFrame();
            // 2. 记录当前时间，用于计算这一帧的处理耗时
            auto end = av_gettime_relative();
            // 3. 计算本帧处理耗时（end - start 是本帧循环花费的时间）
            int64_t duration = (end - start) * 10;

            // 4. 计算帧的显示时间戳 PTS（关键：减去暂停时间，保证画面不跳变）
            overlayPts = av_gettime_relative() * 10 + duration - pauseTime * 10;
            // 5. 给编码帧设置时间戳
            encodeFrame->pkt_dts = overlayDts; // 解码时间戳
            encodeFrame->pts = overlayPts; // 显示时间戳

            // 6. 把最终画面发送给编码器（进行H264编码、推流、录制）
            filter->sendEncodeFrame(encodeFrame);
            // 7. 重置叠加背景，为下一帧画面叠加做准备
            overlayProcessor->resetBackground();
            //            std::cout << "has encoder" << std::endl;
            //            std::cout << "pauseTime:" << pauseTime <<std::endl;
        }
    }

}

void FFVFilterThread::overlayFrame(AVFrame *frame,int type){
    if (frame) {
        // 2. 获取叠加位置和大小，获取 “小窗口” 要显示在屏幕的哪个位置、多大
        capWindow->getOverlayPos(&overlayX, &overlayY, &overlayWidth, &overlayHeght, type);
        // 3. 把帧交给叠加处理器，用于画面叠加（画中画/水印/摄像头悬浮）
        overlayProcessor->sendOverlayImage(av_frame_clone(frame), overlayX, overlayY, overlayWidth, overlayHeght);
        // 4. 释放原始帧，防止内存泄漏
        av_frame_free(&frame);
    }
}

