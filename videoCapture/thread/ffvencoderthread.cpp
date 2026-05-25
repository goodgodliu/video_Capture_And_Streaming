#include "ffvencoderthread.h"
#include"queue/ffvframequeue.h"
#include"queue/ffvpacketqueue.h"
#include"encoder/ffvencoder.h"
#include"muxer/ffmuxer.h"
#include"decoder/ffvdecoder.h"
#include"clock/ffglobalclock.h"
#include"filter/ffvfilter.h"
FFVEncoderThread::FFVEncoderThread()
{

}

FFVEncoderThread::~FFVEncoderThread()
{
}

void FFVEncoderThread::init(FFVFilter* vFilter_,FFVEncoder*vEncoder_,FFMuxer *muxer_,FFVFrameQueue *frmQueue_)
{
    vFilter = vFilter_;
    vEncoder = vEncoder_;
    muxer = muxer_;
    frmQueue = frmQueue_;
}

void FFVEncoderThread::wakeAllThread()
{
    if(frmQueue){
        frmQueue->wakeAllThread();
    }
    if(vEncoder){
        vEncoder->wakeAllThread();
    }
}

void FFVEncoderThread::close()
{
    if(vEncoder){
        vEncoder->close();
    }

    firstFrame = true;
    firstFramePts = 0;

    streamIndex = -1;

}

void FFVEncoderThread::run()
{

    while(!m_stop){

//        std::cout << "vEncoder Thread run " << std::endl;
        AVFrame* frame = frmQueue->dequeue();
        if(frame == nullptr){
            m_stop = true;
            break;
        }
        //第一次运行 → 初始化编码器（只执行一次
        if(streamIndex == -1){
            initEncoder(frame);
        }

        // 第一帧特殊处理：记录基准时间戳
        if(firstFrame){
            firstFramePts = frame->pts;  // 记录第一帧的绝对PTS
            firstFrame = false;         
            vEncoder->encode(frame, streamIndex,0,timeBase);
        }
        else{
            // 计算当前帧的相对PTS
            int64_t relativePts = frame->pts - firstFramePts;
            vEncoder->encode(frame, streamIndex, relativePts,timeBase);
//            std::cerr << "relativePTS: " << relativePts << std::endl;
        }


        av_frame_unref(frame);
        av_frame_free(&frame);
    }
}
void FFVEncoderThread::initEncoder(AVFrame*frame)
{
    frameRate = vFilter->getFrameRate();
//    frameRate = {30,1};
    timeBase = vFilter->getTimeBase();
//    timeBase ={1,10000000};

    //使用帧率和帧信息，初始化视频编码器
    vEncoder->initVideo(frame,frameRate);

    muxer->addStream(vEncoder->getCodecCtx());
    streamIndex = muxer->getVStreamIndex();
}
