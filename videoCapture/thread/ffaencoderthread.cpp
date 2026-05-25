#include "ffaencoderthread.h"
#include"queue/ffaframequeue.h"
#include"queue/ffapacketqueue.h"
#include"encoder/ffaencoder.h"
#include"muxer/ffmuxer.h"
#include"decoder/ffadecoder.h"
#include"filter/ffafilter.h"

FFAEncoderThread::FFAEncoderThread()
{

}

FFAEncoderThread::~FFAEncoderThread()
{

}

void FFAEncoderThread::init(FFAFilter* aFilter_,FFAEncoder *aEncoder_, FFMuxer *muxer_, FFAFrameQueue *frmQueue_)
{
    aEncoder = aEncoder_;
    muxer = muxer_;
    frmQueue = frmQueue_;
    aFilter = aFilter_;
}

void FFAEncoderThread::close()
{
    if(aEncoder){
        aEncoder->close();
    }

    firstFrame = true;    // 标记是否为第一帧
     firstFramePts = 0;  // 用于存储第一帧的绝对PTS

     streamIndex = -1;
}

void FFAEncoderThread::wakeAllThread()
{
    if(frmQueue){
        frmQueue->wakeAllThread();
    }
    if(aEncoder){
        aEncoder->wakeAllThread();
    }

}

void FFAEncoderThread::run()
{


    while(!m_stop){
        AVFrame* frame = frmQueue->dequeue();
//        std::cerr << "aEncoderFrmQueue dequeue !" << std::endl;
        if(frame == nullptr){
            m_stop = true;
            break;
        }
        //第一次运行时：流索引未初始化，调用函数初始化音频编码器
        if(streamIndex == -1){
            initEncoder(frame);
        }

        // 处理【第一帧音频】：特殊处理时间戳
        if(firstFrame){
            firstFramePts = frame->pts;  // 记录第一帧的绝对PTS
            firstFrame = false;

            // 第一帧的相对PTS为0
            aEncoder->encode(frame, streamIndex, 0, audioTimeBase);
        }
        else{
            // 计算当前帧的相对PTS
            int64_t relativePts = frame->pts - firstFramePts;
            // 编码当前音频帧，传入计算好的相对时间戳
            aEncoder->encode(frame, streamIndex, relativePts,  audioTimeBase);
//            std::cerr << "relativePTS: " << relativePts<< std::endl;
        }


        av_frame_unref(frame);
        av_frame_free(&frame);
    }
}

void FFAEncoderThread::initEncoder(AVFrame* frame)
{
    audioTimeBase = aFilter->getTimeBase();
    aEncoder->initAudio(frame);

    muxer->addStream(aEncoder->getCodecCtx());
    streamIndex = muxer->getAStreamIndex();
}
