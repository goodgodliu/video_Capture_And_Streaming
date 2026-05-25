#ifndef FFFACEDETECTOR_H
#define FFFACEDETECTOR_H

#include<opencv2/opencv.hpp>
#include<atomic>
#include"ffvideoadapter.h"

/**
 * @class FFFaceDetector
 * @brief 人脸检测与美化处理类
 * @details 该类基于OpenCV的级联分类器实现正脸/侧脸检测，并对检测到的人脸区域进行
 *          亮度提升和平滑处理，支持多线程安全的参数配置
 */
class FFFaceDetector
{
public:
    FFFaceDetector();
    ~FFFaceDetector();

    void init();
    /**
     * @brief 人脸检测与美化处理核心函数
     * @param frame 输入的AVFrame格式视频帧（原始视频帧）
     * @return AVFrame* 处理后的视频帧（已美化人脸区域）
     * @details 对输入帧进行人脸检测，对检测到的人脸区域进行亮度提升和双边滤波平滑，
     *          并保证人脸检测结果的连续性（平滑过渡）
     */
    AVFrame* detectFace(AVFrame* frame);

    void setSmoothValue(int value);
    void setWhiteValue(int value);

private:
    // 正脸检测分类器指针（基于LBP特征的级联分类器）
    cv::CascadeClassifier* faceDetector = nullptr;
    // 侧脸检测分类器指针（基于Haar特征的级联分类器）
    cv::CascadeClassifier* profileDetector = nullptr;
    // 视频帧转换适配器指针（用于AVFrame <-> cv::Mat格式转换）
    FFVideoAdapter* adapter = nullptr;

    // 上一帧检测到的人脸区域集合（用于保证检测结果的平滑性）
    std::vector<cv::Rect>lastFaces;
    // 连续未检测到人脸的帧数计数器（用于控制lastFaces的清空逻辑）
    size_t noFaceCount = 0;

    // 人脸平滑强度值（原子变量，支持多线程安全读写）
    std::atomic<int> smoothValue;
    // 人脸美白强度值（原子变量，支持多线程安全读写）
    std::atomic<int> whiteValue ;

};

#endif // FFFACEDETECTOR_H
