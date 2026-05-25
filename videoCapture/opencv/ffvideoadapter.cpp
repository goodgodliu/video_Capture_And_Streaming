#include "ffvideoadapter.h"

FFVideoAdapter::FFVideoAdapter()
{

}

FFVideoAdapter::~FFVideoAdapter()
{
    if(sws_ctx){
        sws_free_context(&sws_ctx);
    }
}

void FFVideoAdapter::initSws(int width, int height)
{
    //如果之前已经创建过转换上下文，先释放旧的上下文，避免内存泄漏
    if(sws_ctx){
        sws_free_context(&sws_ctx);
    }
    //进行FFmpeg 格式转换，有BGR24转换成YUV420P
    sws_ctx = sws_getContext(
                width, height, AV_PIX_FMT_BGR24,
                width, height, AV_PIX_FMT_YUV420P,
                SWS_FAST_BILINEAR, nullptr, nullptr, nullptr
                );
    //记录当前宽高
    lastW = width;
    lastH = height;

    if (!sws_ctx) {
        std::cerr << "Error: Could not initialize SwsContext!" << std::endl;
        return;
    }
}

//把 OpenCV 的图像（cv::Mat BGR 格式）转换成 FFmpeg 能用的视频帧（AVFrame YUV420P 格式）
AVFrame *FFVideoAdapter::convertMatToFrame(const cv::Mat& bgrMat)
{
    AVFrame* frame = av_frame_alloc();
    if (!frame) {
        std::cerr << "Error: Could not allocate video frame!" << std::endl;
        return nullptr;
    }

    //记录mat的宽高
    int width = bgrMat.cols;
    int height = bgrMat.rows;
    //设置转换后帧的格式、宽、高
    frame->format = AV_PIX_FMT_YUV420P;
    frame->width = width;
    frame->height = height;

    //创建帧的缓冲区
    int ret = av_frame_get_buffer(frame, 0);
    if (ret < 0) {
        std::cerr << "Error: Could not allocate the video frame data!" << std::endl;
        av_frame_free(&frame);
        return nullptr;
    }

    //把 OpenCV 的图像数据包装成 FFmpeg 能识别的格式
    //bgrMat.data：图像的像素数据首地址（图片本身在哪）
    //bgrMat.step：图像一行有多少个字节（一行的总长度）
    int bgrLinesize[1] = { static_cast<int>(bgrMat.step) };
    const uint8_t* bgrData[1] = { bgrMat.data };

    //检查 “图像转换器” 是否需要重新创建：转换器不存在 或 图像宽高变了 → 就重新创建转换器！
    if(sws_ctx == nullptr || lastW != width ||lastH != height){
        initSws(width,height);
    }
    //进行格式变换
    sws_scale(
                sws_ctx, bgrData, bgrLinesize, 0, height,
                frame->data, frame->linesize
                );


    return frame;
}

//把 FFmpeg 的 AVFrame（YUV420P 格式）转换成 OpenCV 的 cv::Mat（BGR 格式）。
cv::Mat FFVideoAdapter::convertFrameToMat(AVFrame *frame)
{
    int width = frame->width;
    int height = frame->height;

    //创建一个存 YUV420P 数据的 OpenCV 矩阵
    cv::Mat yuvMat(height * 3 / 2, width, CV_8UC1);

    //拷贝 Y 分量（亮度数据）
    memcpy(yuvMat.data, frame->data[0], width * height);
    //拷贝 U 分量（色度）
    memcpy(yuvMat.data + width * height, frame->data[1], width * height / 4);
    //拷贝 Y 分量（色度）
    memcpy(yuvMat.data + width * height * 5 / 4, frame->data[2], width * height / 4);

    //创建图用于接受转换好的数据
    cv::Mat bgrMat;
    //使用OpenCV 自带颜色空间转换  COLOR_YUV2BGR_I420:把 I420 格式的 YUV 图像 → 转换成 BGR 彩色图像
    cv::cvtColor(yuvMat, bgrMat, cv::COLOR_YUV2BGR_I420);

    return bgrMat;
}


