#ifndef FFARESAMPLER_H
#define FFARESAMPLER_H

extern "C"{
#include "libavformat/avformat.h"
#include "libswresample/swresample.h"
#include "libavutil/channel_layout.h"
}
#include <iostream>

class FFAudioPars;
class FFAResampler{
public:
    explicit FFAResampler();
    ~FFAResampler();

    //初始化重采样参数
    void init(FFAudioPars* src, FFAudioPars* dst);
    //执行音频重采样
    void resample(AVFrame* srcFrame, AVFrame** dstFrame);

private:
    void initSwr();
    /**
     * @brief 分配目标音频帧内存
     * @param aPars 音频参数
     * @param nbSamples 帧内样本数量
     * @param srcFrame 参考源帧（用于对齐等）
     * @return 分配好的AVFrame
     */
    AVFrame* allocFrame(FFAudioPars* aPars, int nbSamples, AVFrame* srcFrame);
    void printError(int ret);

private:
    SwrContext* swrCtx = nullptr;    // FFmpeg 重采样上下文（核心句柄）

    FFAudioPars* srcPars = nullptr;  // 源音频参数（输入）
    FFAudioPars* dstPars = nullptr;  // 目标音频参数（输出）

    AVChannelLayout srcLayout;       // 源音频声道布局
    AVChannelLayout dstLayout;       // 目标音频声道布局
};

#endif // FFARESAMPLER_H
