#include "ffvencoder.h"
#include"queue/ffvframequeue.h"
#include"queue/ffvpacketqueue.h"

FFVEncoder::FFVEncoder()
{

}

FFVEncoder::~FFVEncoder()
{
    close();

}

void FFVEncoder::init(FFVPacketQueue *pktQueue_){
    pktQueue = pktQueue_;
}

void FFVEncoder::close()
{
    std::lock_guard<std::mutex>lock(mutex);
    if(codecCtx){
        avcodec_free_context(&codecCtx);
        codecCtx = nullptr;
    }
    if(vPars){
        delete vPars;
        vPars = nullptr;
    }

    lastPts = -1;

}

void FFVEncoder::wakeAllThread()
{
    if(pktQueue){
        pktQueue->wakeAllThread();
    }
}
/**
 * @brief 初始化视频编码器（根据输入帧和帧率创建并配置H264编码器）
 * @param frame  参考帧，用于获取宽、高信息
 * @param fps    编码目标帧率
 */
void FFVEncoder::initVideo(AVFrame *frame,AVRational fps)
{
    std::lock_guard<std::mutex>lock(mutex);
    vPars = new FFVEncoderPars();
    vPars->biteRate = 2 * 1024 * 1024; //2M
    vPars->width = frame->width;
    vPars->height = frame->height;
    vPars->videoFmt = AV_PIX_FMT_YUV420P;
    vPars->frameRate = fps;

    //查找H264编码器
#if 1
    const AVCodec* codec = avcodec_find_encoder(AV_CODEC_ID_H264); //cpu软编码
#else
    // const AVCodec* codec = avcodec_find_encoder_by_name("h264_amf"); //只能用于AMD显卡
    const AVCodec* codec = avcodec_find_encoder_by_name("h264_nvenc"); //只能用于英伟达显卡
#endif
    if(codec == nullptr){
        std::cerr << "Find H264 Codec Fail !" << std::endl;
        return;
    }

    // 3. 分配编码器上下文（FFmpeg 核心对象）
    codecCtx = avcodec_alloc_context3(codec);
    if(codecCtx == nullptr){
        std::cerr << "Alloc CodecCtx Fail !" << std::endl;
        return;
    }

    codecCtx->width = vPars->width;
    codecCtx->height = vPars->height;
    codecCtx->framerate = vPars->frameRate;
    codecCtx->time_base = AVRational{vPars->frameRate.den,vPars->frameRate.num};
    codecCtx->pix_fmt = vPars->videoFmt;
    codecCtx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER; //全局头信息，不设置就没有封面

    codecCtx->max_b_frames = 0;  // 禁用B帧
    codecCtx->gop_size = 12;     // 合理关键帧间隔，每12帧一个I帧
    codecCtx->keyint_min = 12;   // 最小关键帧间隔
    codecCtx->flags |= AV_CODEC_FLAG_LOW_DELAY;  // 低延迟模式
    // 多线程编码（默认关闭，需要时开启）
#if 0
    codecCtx->thread_type = FF_THREAD_FRAME;
    codecCtx->thread_count = 8;
#endif

    // 配置编码器参数（实时推流专用）
    AVDictionary* codec_options = nullptr;
#if 0
    av_dict_set(&codec_options, "usage", "3", 0);
    av_dict_set(&codec_options,"max_b_frames","0",0);
    av_dict_set(&codec_options,"latency","true",0);
#else
    av_dict_set(&codec_options, "tune", "zerolatency", 0); // 0延迟（最重要），通过 avcodec_open2 传给编码器
    av_dict_set(&codec_options, "preset", "ultrafast", 0); // 超快速度（最低CPU占用）
#endif

     // 7. 打开编码器（使配置生效）
    int ret = avcodec_open2(codecCtx,codec,&codec_options);
    if(ret < 0){

        printError(ret);
        return;
    }
    // 释放参数字典
    av_dict_free(&codec_options);

}

int FFVEncoder::encode(AVFrame *frame, int streamIndex, int64_t pts, AVRational timeBase)
{
    std::lock_guard<std::mutex>lock(mutex);

    if(frame == nullptr || codecCtx == nullptr) {
        std::cout << "nullptr" << std::endl;
        return 0;
    }

    //时间戳 PTS 转换,输入的时间戳 → 转换成编码器能识别的单位codecCtx->time_base
    pts = av_rescale_q(pts,timeBase,codecCtx->time_base);
    //PTS 必须递增（视频播放的关键）
    if(pts <= lastPts){ //修正
        pts = lastPts + 1;
    }
    lastPts = pts;

//    std::cout<<"rescale pts:"<<pts<<std::endl;
    //把时间戳设置给画面
    frame->pts = pts;


    int ret = avcodec_send_frame(codecCtx,frame);
    if(ret < 0){
        printError(ret);
        return -1;
    }


    while(1){
        AVPacket* pkt = av_packet_alloc();
        ret = avcodec_receive_packet(codecCtx,pkt);
        //数据不足，需要继续送帧（正常）
        if(ret == AVERROR(EAGAIN)){
            av_packet_free(&pkt);

            //            std::cerr<<"Encode Video AVERROR(EAGAIN)" << std::endl;
            break;
        }
        else if(ret == AVERROR_EOF){
            //编码结束（文件末尾 / 停止推流）
            std::cout << "Encode Video EOF !" << std::endl;
            av_packet_free(&pkt);
            break;
        }
        else if(ret < 0){
            //            std::cerr << "Encode Video Frame Fail !" << std::endl;
            printError(ret);
            av_packet_free(&pkt);
            av_frame_unref(frame);
            av_frame_free(&frame);
            return -1;
        }
        else{
            pkt->stream_index = streamIndex; // 设置属于视频流
//            std::cerr<<"enqueue pkt !"<<std::endl;
            //            std::cout<<"video packet pts:"<<pkt->pts<<std::endl;
            //            std::cout<<"video packet dts:"<<pkt->dts<<std::endl;
            //            std::cout<<"video packet duration:"<<pkt->duration<<std::endl;
            pktQueue->enqueue(pkt); // 放进数据包队列
            av_packet_free(&pkt);
        }
    }


    return 0;
}

AVCodecContext *FFVEncoder::getCodecCtx()
{
//    std::lock_guard<std::mutex>lock(mutex);
    return codecCtx;
}
//获取编码器参数结构体指针
FFVEncoderPars *FFVEncoder::getEncoderPars()
{
//    std::lock_guard<std::mutex>lock(mutex);
    return vPars;
}

void FFVEncoder::printError(int ret)
{
    char errorBuffer[AV_ERROR_MAX_STRING_SIZE];
    int res = av_strerror(ret,errorBuffer,sizeof errorBuffer);
    if(res < 0){
        std::cerr << "Unknow Error!" << std::endl;
    }
    else{
        std::cerr << "Error:" << errorBuffer << std::endl;
    }
}
