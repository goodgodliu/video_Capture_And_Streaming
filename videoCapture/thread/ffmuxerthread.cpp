#include "ffmuxerthread.h"
#include"muxer/ffmuxer.h"
#include"queue/ffapacketqueue.h"
#include"queue/ffvpacketqueue.h"
#include"encoder/ffaencoder.h"
#include"encoder/ffvencoder.h"
#include"queue/ffpacket.h"
#include"event/ffcaptureprocessevent.h"
#include"queue/ffeventqueue.h"

#define CAPTURE_TIME 60

FFMuxerThread::FFMuxerThread()
{
    vTimeBase = {-1, -1};
    aTimeBase = {-1 ,-1};
}

FFMuxerThread::~FFMuxerThread()
{

}

/**
 * @brief 初始化混流线程核心参数
 * @param aPktQueue_ 音频Packet队列指针
 * @param vPktQueue_ 视频Packet队列指针
 * @param muxer_ 混流封装器指针（负责音视频封装为指定格式）
 * @param aEncoder_ 音频编码器指针（用于获取音频时间基等信息）
 * @param vEncoder_ 视频编码器指针（用于获取视频时间基等信息）
 * @param captureCtx_ 采集上下文指针（用于发送采集进度事件）
 */
void FFMuxerThread::init(FFAPacketQueue *aPktQueue_, FFVPacketQueue *vPktQueue_, FFMuxer *muxer_, FFAEncoder *aEncoder_, FFVEncoder *vEncoder_
                         ,FFCaptureContext* captureCtx_)
{
    aPktQueue = aPktQueue_;
    vPktQueue = vPktQueue_;

    aEncoder = aEncoder_;
    vEncoder = vEncoder_;

    muxer = muxer_;

    captureCtx = captureCtx_;
}

void FFMuxerThread::close()
{
    if(muxer){
        muxer->close();
    }

    aTimeBase = {-1 ,-1};
    vTimeBase = {-1, -1};

    aEncoder = nullptr;
    vEncoder = nullptr;

    lastProcessTime = 0;
}

void FFMuxerThread::wakeAllThread()
{
    if(vPktQueue){
        vPktQueue->wakeAllThread();
    }
    if(aPktQueue){
        aPktQueue->wakeAllThread();
    }
}

void FFMuxerThread::run() {
    //audioFinish = true → 音频包已处理完，可以取下一包
    //videoFinish = true → 视频包已处理完，可以取下一包
    bool audioFinish = true;
    bool videoFinish = true;

//    std::cout << "before m_stop = "<<m_stop << std::endl;
    //写 MP4/rtmp/rtsp流媒体文件的 文件头
    muxer->writeHeader();
//    std::cout << "after m_stop = "<<m_stop << std::endl;

    FFPacket *audioPkt = nullptr;
    FFPacket *videoPkt = nullptr;
    AVPacket *aPacket = nullptr;
    AVPacket *vPacket = nullptr;

    double audioPtsSec = 0;
    double videoPtsSec = 0;

    int ret = 0;
    while (!m_stop) {
//        std::cout << "in muxer loop..." << std::endl;
        if(audioFinish){
            // 音频取包（取完一帧才会再取下一帧）
            std::lock_guard<std::mutex> lock(mutex);
            audioPkt = aPktQueue->dequeue();
//            std::cout << "audioPkt dequeue" << std::endl;
            if(audioPkt == nullptr){
                m_stop = true;
                std::cerr << "audioPkt is nullptr" << std::endl;
                continue;
            }

            aPacket = &audioPkt->packet;
             // 第一次取包：初始化时间基
            if(aTimeBase.den == -1 && aTimeBase.num == -1){
                aTimeBase = aEncoder->getCodecCtx()->time_base;
            }
            // 计算音频播放时间（秒）
            audioPtsSec = aPacket->pts * av_q2d(aEncoder->getCodecCtx()->time_base);
//            std::cout <<"audio pts:" <<aPacket->pts << std::endl;
            // 时间为负，无效包，扔掉
            if(audioPtsSec < 0){
                audioFinish = true;
                av_packet_unref(aPacket);
                av_packet_free(&aPacket);
                continue;
            }
        }
        if(videoFinish){
            std::lock_guard<std::mutex> lock(mutex);
            videoPkt = vPktQueue->dequeue();
//             std::cout << "videoPkt dequeue" << std::endl;
            if(videoPkt == nullptr){
                std::cerr << "audioPkt is nullptr" << std::endl;
                m_stop = true;
                continue;
            }

            vPacket = &videoPkt->packet;

            // 第一次取包：初始化时间基
            if(vTimeBase.den == -1 && vTimeBase.num == -1){
                vTimeBase = vEncoder->getCodecCtx()->time_base;
//                std::cout << "vEncoder getCodecCtx" << std::endl;
            }
            videoPtsSec = vPacket->pts * av_q2d(vTimeBase);
            if(videoPtsSec < 0){
                videoFinish = true;
                av_packet_unref(vPacket);
                av_packet_free(&vPacket);
                continue;
            }
//            std::cout << "video pts: " <<vPacket->pts << std::endl;
        }


//        std::cout << "muxer thread stated !" << std::endl;
        // audioPtsSec  < videoPtsSec 音频落后与视频 → 写入音频
        if(audioPtsSec  < videoPtsSec){
//            std::cout<<"audio Finish:"<<audioPtsSec<<std::fixed<<std::endl;
            //调用封装器，把音频包写入 MP4/网络流
            ret = muxer->mux(aPacket);
            //写入失败
            if(ret < 0){
                std::cerr << "Mux Audio Fail !" << std::endl;
                m_stop = true;
                return;
            }
            audioFinish = true;  // 音频处理完了，可以取下一包
            videoFinish = false; // 视频还没处理，暂时先不要取新的

            //发送一个录制进度事件
            sendCaptureProcessEvent(audioPtsSec);
        }
        // audioPtsSec  >= videoPtsSec 视频落后与音频 → 写入视频
        else{
//            std::cout<<"video Finish:"<<videoPtsSec<<std::fixed<<std::endl;
            ret = muxer->mux(vPacket);
            if(ret < 0){
                std::cerr << "Mux Video Fail !" << std::endl;
                m_stop = true;
                return;
            }
//            std::cout<<"audio Finish:"<<audioPtsSec<<std::fixed<<std::endl;


            videoFinish = true;
            audioFinish = false;

            sendCaptureProcessEvent(videoPtsSec);

        }

        //        if(audioPtsSec >= CAPTURE_TIME && videoPtsSec >= CAPTURE_TIME){
        //            break;
        //        }
    }

    // 写入文件尾部
    muxer->writeTrailer();
}

// 功能：每隔 1 秒，向外发送一次当前录制了多少秒，用来更新 UI 进度条
void FFMuxerThread::sendCaptureProcessEvent(double seconds)
{
    //只有当前时间 - 上次发送时间 > 1秒时，才发送事件
    if(seconds - lastProcessTime > 1.0){
        // 创建一个进度事件
        FFEvent* captureProcessEv = new FFCaptureProcessEvent(captureCtx,static_cast<int64_t>(seconds));
        // 把事件放入全局事件队列，让 UI 主线程接收
        FFEventQueue::getInstance().enqueue(captureProcessEv);

        //记录这次发送进度事件的时间
        lastProcessTime = seconds;
    }
}


