#ifndef FFCAPTURECONTEXT_H
#define FFCAPTURECONTEXT_H

#include"ui/ffcapwindow.h"

#include"render/ffvrender.h"

#include"thread/ffadecoderthread.h"
#include"thread/ffvdecoderthread.h"
#include"thread/ffaencoderthread.h"
#include"thread/ffvencoderthread.h"
#include"thread/ffafilterthread.h"
#include"thread/ffvfilterthread.h"
#include"thread/ffmuxerthread.h"
#include"thread/ffdemuxerthread.h"

#include"filter/ffafilter.h"
#include"filter/ffvfilter.h"

#include"demuxer/ffdemuxer.h"

#include"encoder/ffaencoder.h"
#include"encoder/ffvencoder.h"

#include"muxer/ffmuxer.h"

namespace FFCaptureContextType{
/*
A_DECODER_SIZE = 2：音频解码器 / 解码线程数组的长度为 2（对应 “声卡、麦克风” 两个音频源）；
A_DEMUXER_SIZE = 2：音频解复用器 / 解复用线程数组的长度为 2（对应 “系统音频、麦克风” 两个音频源）；
V_DECODER_SIZE = 3：视频解码器 / 解码线程数组的长度为 3（对应 “屏幕、摄像头、视频文件” 三个视频源）；
V_DEMUXER_SIZE = 3：视频解复用器 / 解复用线程数组的长度为 3（对应 “屏幕、摄像头、视频文件” 三个视频源）。
*/
constexpr size_t A_DECODER_SIZE = 2;
constexpr size_t A_DEMUXER_SIZE = 2;
constexpr size_t V_DECODER_SIZE = 3;
constexpr size_t V_DEMUXER_SIZE = 3;

/*
SCREEN：屏幕采集；
CAMERA：摄像头采集；
VIDEO：视频文件输入；
AUDIO：系统音频输入；
MICROPHONE：麦克风采集；
NOTYPE：无类型（默认 / 无效标识）。
*/
enum demuxerType{
    SCREEN,CAMERA,VIDEO,AUDIO,MICROPHONE,NOTYPE
};

/*
为视频解复用器（3 个：屏幕、摄像头、视频）分配索引 0、1、2；
为音频解复用器（2 个：系统音频输入、麦克风）分配索引 0、1；
最后一位 -1 作为 “无效索引” 标识（匹配 NOTYPE 类型）；
本质是建立 “解复用器类型（如 SCREEN/CAMERA）” 与 “数组下标” 的映射，方便通过索引快速定位对应的解复用器实例。
*/
constexpr int demuxerIndex[A_DEMUXER_SIZE+V_DEMUXER_SIZE + 1]{
    0,1,2,
    0,1,-1
};

};

class FFCaptureContext
{
public:
    FFCaptureContext();
    ~FFCaptureContext();

public:
    //音频解码线程：【声卡】、【麦克风】
    FFADecoderThread* aDecoderThread[FFCaptureContextType::A_DECODER_SIZE];

    //视频解码线程：【屏幕】、【摄像头】、【视频】
    FFVDecoderThread* vDecoderThread[FFCaptureContextType::V_DECODER_SIZE];

    //音频解复用线程：【音频】、【麦克风】
    FFDemuxerThread* aDemuxerThread[FFCaptureContextType::A_DEMUXER_SIZE];
    //视频解复用线程 【屏幕】、【摄像头】、【视频】
    FFDemuxerThread* vDemuxerThread[FFCaptureContextType::V_DEMUXER_SIZE];

    //音频解码packet包队列
    FFAPacketQueue* aDecoderPktQueue[FFCaptureContextType::A_DECODER_SIZE];

    //视频解码packet包队列
    FFVPacketQueue* vDecoderPktQueue[FFCaptureContextType::V_DECODER_SIZE];

    //视频编码packet包队列
    FFVPacketQueue* vEncoderPktQueue;

    //音频编码packet包队列
    FFAPacketQueue* aEncoderPktQueue;

    //音频解码帧队列
    FFAFrameQueue* aDecoderFrmQueue[FFCaptureContextType::A_DECODER_SIZE];

    //视频解码帧队列
    FFVFrameQueue* vDecoderFrmQueue[FFCaptureContextType::V_DECODER_SIZE];

    //视频filter编码Frame队列
    FFVFrameQueue* vFilterEncoderFrmQueue;

    //音频filter编码Frame队列
    FFAFrameQueue* aFilterEncoderFrmQueue;

    //视频渲染帧队列：【视频文件】
    FFVFrameQueue* vRenderFrmQueue;

    //音频解复用器
    FFDemuxer* aDemuxer[FFCaptureContextType::A_DEMUXER_SIZE];

    //视频解复用器
    FFDemuxer* vDemuxer[FFCaptureContextType::V_DEMUXER_SIZE];

    //音频解码器
    FFADecoder* aDecoder[FFCaptureContextType::A_DECODER_SIZE];

    //视频解码器
    FFVDecoder* vDecoder[FFCaptureContextType::V_DECODER_SIZE];

    //视频渲染器
    FFVRender* vRender;

    //复用器
    FFMuxer* muxer;

    //复用线程
    FFMuxerThread* muxerThread;

    //音频编码器
    FFAEncoder* aEncoder;

    //音频编码线程
    FFAEncoderThread * aEncoderThread;

    //视频编码器
    FFVEncoder* vEncoder;

    //视频编码线程
    FFVEncoderThread* vEncoderThread;

    //视频过滤器
    FFVFilter* vFilter;

    //视频过滤线程
    FFVFilterThread* vFilterThread;

    //音频过滤器
    FFAFilter* aFilter;

    //音频滤镜线程
    FFAFilterThread* aFilterThread;




    //UI窗口
    FFCapWindow* capWindow;
};


#endif
