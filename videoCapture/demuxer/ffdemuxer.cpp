#include "ffdemuxer.h"
#include "queue/ffapacketqueue.h"
#include "queue/ffvpacketqueue.h"
#include <iostream>
#include"clock/ffglobalclock.h"
#include"capture/ffcapturecontext.h"

using namespace FFCaptureContextType;

FFDemuxer::FFDemuxer()
{}

FFDemuxer::~FFDemuxer() {
    close();
}

/**
 * @brief 初始化解封装器核心参数
 * @param url_ 媒体资源地址（本地文件路径/网络流地址如RTSP/RTMP等）
 * @param format_ 强制指定的封装格式（如"rtsp"、"flv"，空字符串则自动探测）
 * @param aPktQueue_ 音频包队列指针，解封装后的音频AVPacket存入该队列
 * @param vPktQueue_ 视频包队列指针，解封装后的视频AVPacket存入该队列
 * @param type 流类型标识（可自定义，如区分本地文件/网络流/设备流等）
 */
void FFDemuxer::init(const std::string &url_, const std::string &format_, FFAPacketQueue *aPktQueue_, FFVPacketQueue *vPktQueue_, int type_)
{
    std::lock_guard<std::mutex> lock(mutex);
    url = url_;
    format = format_;
    aPktQueue = aPktQueue_;
    vPktQueue = vPktQueue_;
    type = type_;
    stopFlag = false;
    initDemuxer();
}

/**
 * @brief 执行解封装核心逻辑
 * @return 执行结果，0表示成功，非0表示失败（参考FFmpeg的错误码定义）
 * @details 循环读取媒体流中的音视频包，分别存入对应的音频/视频队列，直到停止标志置位
 */
int FFDemuxer::demux()
{
    std::lock_guard<std::mutex> lock(mutex);
    AVPacket* packet = av_packet_alloc();
    av_init_packet(packet);

    if(fmtCtx == nullptr){
        return -1;
    }

//    if(type == VIDEO){
//        av_usleep(5000); //防止过快
//    }

    // 从音视频文件或输入流中读取一帧音视频数据到 packet 中
    int ret = av_read_frame(fmtCtx,packet);

    if(ret < 0){
        if(ret == AVERROR_EOF){
            // 读到流末尾（文件播放完毕、设备停止等）
            if(aPktQueue){
                // 音频队列指针不为空时，向音频队列插入空包，通知解码线程结束
                aPktQueue->enqueueNull();
                av_packet_unref(packet);
                av_packet_free(&packet);
            }
            if(vPktQueue){
                // 视频队列指针不为空时，向视频队列插入空包，通知解码线程结束
                vPktQueue->enqueueNull();
                av_packet_unref(packet);
                av_packet_free(&packet);
            }
            std::cout<<"AVERROR_EOF"<<std::endl;
            return 1;
        }
        // 其他错误：打印错误信息，关闭流，释放资源
        else{
            printError(ret);
            avformat_close_input(&fmtCtx);
            av_packet_free(&packet);
            return -1;
        }
    }

    //如果收到停止标志，直接退出，不再处理数据包
    if(stopFlag){
        return 0;
    }

    // 判断数据包属于音频流，并放入音频队列
    if(aStream && packet->stream_index == aStream->index){
        if(aPktQueue){
//             FFGlobalClock::getInstance()->setAudioClock(av_gettime_relative()* 10);
            // 将视频数据包加入队列，供后续解码
            aPktQueue->enqueue(packet);
            av_packet_free(&packet);
        }
        else{
            // 无队列则释放数据包
            av_packet_unref(packet);
            av_packet_free(&packet);

        }
        //                std::cout << "stream: audio" <<std::endl;
    // 判断数据包属于视频流，并放入视频队列
    }
    else if(vStream && packet->stream_index == vStream->index){
        if(vPktQueue){
//            FFGlobalClock::getInstance()->setVideoClock(av_gettime_relative()* 10);

            if(type == VIDEO){
//                std::cout << "pts:" <<packet->pts << std::endl;
            }
            vPktQueue->enqueue(packet);
            av_packet_free(&packet);
        }
        else{
            av_packet_unref(packet);
            av_packet_free(&packet);
        }

        //                std::cout << "stream pakcet: video" <<std::endl;
    }


    return 0;
}

AVStream *FFDemuxer::getAStream()
{
    std::lock_guard<std::mutex> lock(mutex);
    return aStream;
}

AVStream *FFDemuxer::getVStream()
{
    std::lock_guard<std::mutex> lock(mutex);
    return vStream;
}

void FFDemuxer::wakeAllThread()
{
    if(vPktQueue)
        vPktQueue->wakeAllThread();
    if(aPktQueue)
        aPktQueue->wakeAllThread();
}

void FFDemuxer::close()
{
    std::lock_guard<std::mutex> lock(mutex);
    stopFlag = true;
    if (fmtCtx) {
        avformat_close_input(&fmtCtx);
        fmtCtx = nullptr;
    }
    if(opts){
        av_dict_free(&opts);
    }

    std::cout << "demuxer close!" << std::endl;
}


void FFDemuxer::printError(int ret)
{
    char errorBuffer[AV_ERROR_MAX_STRING_SIZE];
    int res = av_strerror(ret,errorBuffer,sizeof errorBuffer);
    if(res < 0){
        std::cerr << "Unknow Error!"<<std::endl;
    }
    else{
        std::cerr<<"Error:"<<errorBuffer<<std::endl;
    }

}

void FFDemuxer::initDemuxer()
{

    // 打印当前要打开的媒体地址，方便调试
    std::cout << "url = "<<url << std::endl;

    // 初始化 FFmpeg 网络模块（支持网络流 RTSP/RTMP 等）
    avformat_network_init();
    // 注册 FFmpeg 设备（摄像头、麦克风、屏幕采集设备）
    avdevice_register_all();

    //CAMERA 输入源位摄像头采集时
    if(type == CAMERA){
        // 摄像头：设置缓冲区大小 1024
        av_dict_set(&opts, "rtbufsize", "1024", 0);
        //        av_dict_set(&opts, "fflags", "nobuffer", 0);
        // 使用 8 线程解码加速
        av_dict_set(&opts,"threads","8",0);
        //        av_dict_set(&opts, "video_size", "640x360", 0);
        // 视频分辨率 1280x720
        av_dict_set(&opts, "video_size", "1280x720", 0);
        // 帧率 30
        av_dict_set(&opts, "framerate", "30", 0);
    }
    else if(type == AUDIO){
        // 系统音频输入：设置音频缓冲区大小 10（降低延迟）
        av_dict_set(&opts, "audio_buffer_size", "10", 0);
//        av_dict_set(&opts, "fflags", "nobuffer", 0);
    }
    else if(type == SCREEN){
        //        av_dict_set(&opts, "fflags", "nobuffer", 0);
        // 屏幕录制：缓冲区 1024
        av_dict_set(&opts, "rtbufsize", "1024", 0);
        av_dict_set(&opts,"threads","8",0);
        av_dict_set(&opts, "framerate", "30", 0);
    }
    else if(type == MICROPHONE){
        av_dict_set(&opts, "audio_buffer_size", "10", 0);
//        av_dict_set(&opts, "fflags", "nobuffer", 0);
    }

    // 根据传入的 format 字符串，查找对应的输入格式（如 dshow、avfoundation、gdigrab）
    inputFmt = av_find_input_format(format.c_str());
    // 真正打开媒体流（mp4/flv文件/摄像头/麦克风/屏幕）
    int ret = avformat_open_input(&fmtCtx,url.c_str(),inputFmt,&opts);
    if(ret < 0){
        avformat_close_input(&fmtCtx);
        printError(ret);
        return;
    }

    // 安全判断：上下文不能为空
    if(fmtCtx == nullptr){
        std::cerr << "nullptr in fmtCtx" << std::endl;
        return;
    }

    // 读取流信息（获取音视频编码参数、时长、帧率等）
    ret = avformat_find_stream_info(fmtCtx,nullptr);
    if(ret < 0){
        avformat_close_input(&fmtCtx);
        printError(ret);
        return;
    }

    // 遍历所有流，找到音频流和视频流，保存指针与时间基
    for(size_t i = 0;i < fmtCtx->nb_streams; ++i){
        // 获取当前流
        AVStream* stream = fmtCtx->streams[i];
        // 获取流参数
        AVCodecParameters*codecPar = stream->codecpar;

        // 如果是音频流
        if(codecPar->codec_type == AVMEDIA_TYPE_AUDIO){
            aStream = stream;
            aTimeBase = stream->time_base;
        }
        // 如果是视频流
        else if(codecPar->codec_type == AVMEDIA_TYPE_VIDEO){
            vStream = stream;
            vTimeBase = stream->time_base;
        }
    }
}

int FFDemuxer::getType()
{
    return type;
}


