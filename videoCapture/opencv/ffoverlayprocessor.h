#ifndef FFOVERLAYPROCESSOR_H
#define FFOVERLAYPROCESSOR_H

#include<opencv2/opencv.hpp>
#include"ffvideoadapter.h"

/**
 * @class FFOverlayProcessor
 * @brief 视频叠加处理器类
 * @details 该类负责将前景图像（AVFrame/cv::Mat格式）叠加到背景画布上，
 *          支持指定叠加位置和尺寸，提供背景重置、叠加结果获取等功能，
 *          内部通过互斥锁保证多线程操作的线程安全。
 */
class FFOverlayProcessor
{
public:
    FFOverlayProcessor();

    void init();
    /**
     * @brief 叠加AVFrame格式的前景图像到背景画布
     * @param frame 待叠加的AVFrame格式图像（需非空）
     * @param x 叠加位置的横坐标（背景画布坐标系）
     * @param y 叠加位置的纵坐标（背景画布坐标系）
     * @param w 叠加图像的宽度
     * @param h 叠加图像的高度
     */
    void sendOverlayImage(AVFrame* frame,int x,int y,int w,int h);
    /**
     * @brief 叠加cv::Mat格式的前景图像到背景画布
     */
    void sendOverlayImage(cv::Mat &mat,int x,int y,int w,int h);
    //重置背景画布
    void resetBackground();
    //获取叠加后的图像（AVFrame格式）
    AVFrame* getOverlayFrame();
private:
    /**
     * @brief 核心叠加逻辑实现函数
     * @details 处理前景图像的缩放、ROI裁剪、边界校验，最终将前景叠加到背景指定位置
     * @param foreground 待叠加的前景图像（cv::Mat格式）
     * @param x 叠加位置的横坐标（背景画布坐标系）
     * @param y 叠加位置的纵坐标（背景画布坐标系）
     * @param w 叠加图像的宽度（缩放后的宽度）
     * @param h 叠加图像的高度（缩放后的高度）
     */
    void overlayImage(cv::Mat &foreground,int x,int y,int w,int h);

private:
    cv::Mat background;                   ///< 背景画布，所有前景图像均叠加到此画布上，默认1920x1080 RGB格式
    FFVideoAdapter* adapter = nullptr;    ///< 视频格式适配器指针，用于AVFrame <-> cv::Mat 格式转换
    std::mutex mutex;                     ///< 互斥锁，保护背景画布的多线程读写操作，保证线程安全
};

#endif // FFOVERLAYPROCESSOR_H
