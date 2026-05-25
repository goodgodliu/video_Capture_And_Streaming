#ifndef FFVRESAMPLER_H
#define FFVRESAMPLER_H

extern "C"{
#include"libavformat/avformat.h"
#include"libswscale/swscale.h"
#include"libavutil/imgutils.h"
}

class FFVideoPars;
class FFVResampler
{
public:
    FFVResampler();
    ~FFVResampler();

    void init(FFVideoPars* srcPars_, FFVideoPars* dstPars_);
    /**
     * @brief 执行视频帧重采样
     * @param srcFrame 源AVFrame（输入帧，需保证有效）
     * @param dstFrame 目标AVFrame（输出帧，指针的指针，由该函数分配/填充）
     * @details 将源帧转换为目标格式/分辨率的帧，内部会处理内存分配和格式转换
     */
    void resample(AVFrame* srcFrame,AVFrame** dstFrame);
private:
    /**
     * @brief 分配目标视频帧内存
     * @param vPars 目标视频参数
     * @param srcFrame 源帧（用于参考时间戳等元数据）
     * @return 分配好内存的AVFrame指针，失败返回nullptr
     * @details 根据目标参数计算所需缓冲区大小，分配内存并初始化AVFrame结构
     */
    AVFrame* allocFrame(FFVideoPars* vPars,AVFrame* srcFrame);
    void initSws();
    void printError(int ret);

private:
    SwsContext* swsCtx = nullptr;    //< swscale上下文，负责图像转换的核心句柄
    FFVideoPars* srcPars = nullptr;  //< 源视频参数指针（分辨率、像素格式等）
    FFVideoPars* dstPars = nullptr;  //< 目标视频参数指针（分辨率、像素格式等）
    uint8_t* vBuffer = nullptr;      //< 视频帧缓冲区，用于存储转换后的图像数据
    int maxbufSize = -1;             //< 最大缓冲区大小，避免重复分配内存
};

#endif // FFVRESAMPLER_H
