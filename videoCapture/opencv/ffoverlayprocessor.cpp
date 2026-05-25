#include "ffoverlayprocessor.h"

FFOverlayProcessor::FFOverlayProcessor()
{
    if(adapter){
        delete adapter;
        adapter = nullptr;
    }
}

void FFOverlayProcessor::init()
{
    //创建一个视频格式适配器
    adapter = new FFVideoAdapter();
    //将背景设置为1920x1080 格式为bgr（CV_8UC3）并初始化为全黑
    background = cv::Mat::zeros(1080,1920,CV_8UC3);
}

void FFOverlayProcessor::sendOverlayImage(AVFrame *frame, int x, int y, int w, int h)
{
    std::lock_guard<std::mutex>lock(mutex);
    if(frame == nullptr){
        std::cout << "nullptr" << std::endl;
        return;
    }
    //把 FFmpeg AVFrame(YUV) → 转成 OpenCV Mat(BGR)
    cv::Mat mat = adapter->convertFrameToMat(frame);
    //将mat叠加到背景图中
    overlayImage(mat,x,y,w,h);

    av_frame_unref(frame);
    av_frame_free(&frame);
}

void FFOverlayProcessor::sendOverlayImage(cv::Mat &mat, int x, int y, int w, int h)
{
    //直接叠加就可以了
    overlayImage(mat,x,y,w,h);
}

void FFOverlayProcessor::resetBackground()
{
    //先释放旧背景画布资源
    background.release();
    //在重新初始化
    background = cv::Mat::zeros(1080,1920,CV_8UC3);
}

AVFrame *FFOverlayProcessor::getOverlayFrame()
{
     std::lock_guard<std::mutex>lock(mutex);
     //将贴好图的背景画布复制一份，格式转换为yuv420p
    AVFrame* frame = adapter->convertMatToFrame(background.clone());
    return frame;
}

void FFOverlayProcessor::overlayImage(cv::Mat &foreground, int x, int y, int w, int h)
{

    // 确定叠加区域的边界（基于调整后的大小）
    //如果 x=-10 → 强制变成 0。 如果 x+w 超出背景宽度 → 强制截断到背景边缘
    int x1 = std::max(x, 0);
    int y1 = std::max(y, 0);
    int x2 = std::min(x + w, background.cols);
    int y2 = std::min(y + h, background.rows);

    // 检查叠加区域是否有效
    if (x1 >= x2 || y1 >= y2) return;

    // 首先将前景图像调整到指定大小，把小图缩放到你想要的 w 宽 h 高
    cv::Mat resized_foreground;
    cv::resize(foreground, resized_foreground, cv::Size(w, h));

    // 计算叠加区域在调整后的前景图上的对应区域。背景被截了多少，小图也要对应截多少
    // 保证重叠区域完全匹配
    int fg_x1 = x1 - x;
    int fg_y1 = y1 - y;
    int fg_x2 = fg_x1 + (x2 - x1);
    int fg_y2 = fg_y1 + (y2 - y1);

    // 验证并调整前景ROI坐标，强制把前景小图的裁剪区域限制在小图内部，绝对不让程序越界、崩溃、花屏。
    // 如果前景小图的裁剪区域跑到小图外面去了 → 进入修复逻辑
    if (fg_x1 < 0 || fg_y1 < 0 || fg_x2 > resized_foreground.cols || fg_y2 > resized_foreground.rows) {
        fg_x1 = std::max(fg_x1, 0); // 不能小于0
        fg_y1 = std::max(fg_y1, 0); // 不能小于0
        fg_x2 = std::min(fg_x2, resized_foreground.cols); // 不能超过小图宽度
        fg_y2 = std::min(fg_y2, resized_foreground.rows); // 不能超过小图高度

        //修正完还无效就直接退出
        if (fg_x1 >= fg_x2 || fg_y1 >= fg_y2) {
            std::cerr << "Adjusted foreground ROI still invalid" << std::endl;
            return;
        }
    }

    // 创建前景图的裁剪区域，从缩放后的小图上，切出真正要贴的那一块。
    cv::Rect roi_fg(fg_x1, fg_y1, fg_x2 - fg_x1, fg_y2 - fg_y1);
    cv::Mat foreground_roi = resized_foreground(roi_fg);

    // 创建背景图的目标区域，在背景大图上，圈出一块矩形区域，得到一个新的 Mat。
    cv::Rect roi_bg(x1, y1, x2 - x1, y2 - y1);
    cv::Mat background_roi = background(roi_bg);

    // 将前景图叠加到背景图上
    foreground_roi.copyTo(background_roi);
}
