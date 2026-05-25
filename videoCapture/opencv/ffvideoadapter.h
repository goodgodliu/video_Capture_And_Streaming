#ifndef FFVIDEOADAPTER_H
#define FFVIDEOADAPTER_H

#include<opencv2/opencv.hpp>

extern "C"{
#include<libavformat/avformat.h>
#include<libswscale/swscale.h>
}

/**
 * @class FFVideoAdapter
 * @brief FFmpeg与OpenCV图像格式转换适配器类
 * @details 提供cv::Mat(OpenCV BGR格式)与AVFrame(FFmpeg YUV420P格式)之间的双向转换能力，
 *          内部封装FFmpeg的swscale库实现高效的像素格式转换
 */
class FFVideoAdapter
{
public:
    FFVideoAdapter();
    ~FFVideoAdapter();

    /**
     * @brief 将OpenCV的BGR格式Mat转换为FFmpeg的YUV420P格式AVFrame
     * @param bgrMat 输入的OpenCV图像矩阵，要求为BGR像素格式（OpenCV默认）
     * @return AVFrame* 转换后的FFmpeg帧指针，失败时返回nullptr；
     *         注意：调用者需自行释放该AVFrame内存（使用av_frame_free）
     */
    AVFrame* convertMatToFrame(const cv::Mat& bgrMat);
    /**
     * @brief 将FFmpeg的YUV420P格式AVFrame转换为OpenCV的BGR格式Mat
     * @param frame 输入的FFmpeg帧指针，要求为YUV420P像素格式
     * @return cv::Mat 转换后的OpenCV图像矩阵，失败时返回空Mat
     */
    cv::Mat convertFrameToMat(AVFrame* frame);
private:
    /**
     * @brief 初始化/重置图像缩放上下文SwsContext
     * @param width 图像宽度
     * @param height 图像高度
     * @details 若已有缩放上下文则先释放，再创建新的上下文，用于BGR24转YUV420P的格式转换
     */
    void initSws(int width,int height);

    // 图像缩放上下文指针，用于管理FFmpeg像素格式转换的上下文状态
    SwsContext* sws_ctx = nullptr;

    // 记录上一次初始化SwsContext时的图像宽度和高度，用于判断是否需要重新初始化
    int lastW = 0,lastH = 0;
};

#endif // FFVIDEOADAPTER_H
