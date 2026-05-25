#include "fffacedetector.h"

FFFaceDetector::FFFaceDetector()
{
    smoothValue = 0;
    whiteValue = 0;
}

FFFaceDetector::~FFFaceDetector()
{
    if(faceDetector){
        delete faceDetector;
        faceDetector = nullptr;
    }
    if(adapter){
        delete adapter;
        adapter = nullptr;
    }
}

void FFFaceDetector::init()
{
    faceDetector = new cv::CascadeClassifier(); //创建正脸检测器
    profileDetector = new cv::CascadeClassifier(); //创建侧脸检测器
    int ret = faceDetector->load("../videoCapture/3rdparty/data/lbpcascades/lbpcascade_frontalface.xml");
    if(!ret){
        std::cerr << "Load lbpcascade_frontalface.xml Fail!" << std::endl;
        return;
    }

    ret = profileDetector->load("../videoCapture/3rdparty/data/haarcascades/haarcascade_profileface.xml");

    if(!ret){
        std::cerr << "Load lbpcascade_profileface.xml Fail!" << std::endl;
        return;
    }

    adapter = new FFVideoAdapter(); //创建格式转换器

    // 创建一个小的测试图像用于预初始化
    cv::Mat testImage = cv::Mat::zeros(100, 100, CV_8UC3);
    cv::Mat testGray;
    cv::cvtColor(testImage, testGray, cv::COLOR_BGR2GRAY); //转成灰度图像

    // 预检测，触发分类器初始化
    std::vector<cv::Rect> testFaces;
    //进行人脸检测，以进行初始化模型
    faceDetector->detectMultiScale(testGray, testFaces, 1.3, 3, 0, cv::Size(30, 30));
    profileDetector->detectMultiScale(testGray, testFaces, 1.3, 3, 0, cv::Size(30, 30));
}


AVFrame* FFFaceDetector::detectFace(AVFrame *frame)
{
    // 开关判断：没开美颜磨皮功能就直接返回
    if(whiteValue.load() == 0 && smoothValue.load() == 0){
        return frame;
    }

    cv::Mat bgrMat = adapter->convertFrameToMat(frame); //将yuv420p转换成rgb
    cv::Mat scaledBgrMat;
    cv::resize(bgrMat, scaledBgrMat, cv::Size(), 0.25, 0.25);  // 缩小75%，缩小到1/4以加速检测速度

    cv::Mat grayMat;
    cv::cvtColor(scaledBgrMat,grayMat,cv::COLOR_BGR2GRAY);
    cv::equalizeHist(grayMat,grayMat); //进行直方图均衡化，可以提高检测成功率
    std::vector<cv::Rect>faces;
    //正脸
    faceDetector->detectMultiScale(grayMat,faces,
                                   1.3, //缩放因子
                                   3,
                                   0,
                                   cv::Size(50,50)); //最小人脸大小，小于50x50的人脸直接不管了

    //侧脸
    std::string text = "Face";
    if(faces.empty()){
        profileDetector->detectMultiScale(grayMat,faces,
                                          1.3, //缩放因子
                                          3,
                                          0,
                                          cv::Size(50,50)); //最小人脸大小
        text = "Profile";
    }

    //再将人脸坐标和宽高都放大 4 倍
    for (auto& face : faces) {
        face.x *= 4; face.y *= 4;
        face.width *= 4; face.height *= 4;
    }


    //保证人脸识别平滑，使得做人脸框 “防抖、不闪烁、不抖动”

    const int noFaceThreshold = 60;
    // 如果这一帧检测到脸了
    if(!faces.empty()){
        lastFaces = std::move(faces);
    }
    else{
        noFaceCount ++; // 没检测到，计数+1
        // 连续60帧都没脸 → 才清空脸框
        if(noFaceCount == noFaceThreshold){
            noFaceCount = 0;
            lastFaces.clear();
        }
    }

    for (const auto& face : lastFaces) {
        // 提取人脸ROI
        //求人脸矩形与图片帧的交集，强制把人脸框限制在图片内部
        cv::Rect roi = face & cv::Rect(0, 0, bgrMat.cols, bgrMat.rows);
        //如果区域无效，跳过
        if (roi.width <= 0 || roi.height <= 0) continue;

        //记录人脸区域， 把人脸区域 “抠” 出来
        cv::Mat faceROI = bgrMat(roi);

        //计算ROI的平均RGB值，meanRGB记录人脸区域里所有像素的平均颜色（平均 B、平均 G、平均 R）
        cv::Scalar meanRGB = cv::mean(faceROI);
        int avgB = static_cast<int>(meanRGB[0]);
        int avgG = static_cast<int>(meanRGB[1]);
        int avgR = static_cast<int>(meanRGB[2]);

        //定义肤色差异阈值 像素颜色 和平均肤色差距 < 40 → 是皮肤 → 美白
        //差距 ≥ 40 → 是五官 / 头发 → 不处理
        const int threshold = 40;

        //对接近平均值的像素增加亮度
        //复制人脸区域（防止改坏原图）
        cv::Mat resultROI = faceROI.clone();
        for (int y = 0; y < faceROI.rows; ++y) {
            //获取指向图像一行像素数据的指针，作用是快速读取、修改这一行的每个像素颜色
            cv::Vec3b* ptr = resultROI.ptr<cv::Vec3b>(y);
            for (int x = 0; x < faceROI.cols; ++x) {
                int b = ptr[x][0];
                int g = ptr[x][1];
                int r = ptr[x][2];

                // 计算与平均值的RGB距离，计算当前像素 和 平均肤色 的差距
                int dist = std::abs(b - avgB) + std::abs(g - avgG) + std::abs(r - avgR);

                // 如果距离小于阈值，则增加亮度，进行人脸美白
                if (dist < threshold) {
                    ptr[x][0] = cv::saturate_cast<uchar>(b + whiteValue);
                    ptr[x][1] = cv::saturate_cast<uchar>(g + whiteValue);
                    ptr[x][2] = cv::saturate_cast<uchar>(r + whiteValue);
                }
            }
        }


        // 应用双边滤波
        int d = smoothValue * 2 + 1; // 滤波核大小
        int sigmaSpace = (smoothValue + 1) * 10; // 空间相似度
        int sigmaColor = sigmaSpace; // 颜色相似度

        cv::Mat finalROI;
        //启动双边滤波（磨皮核心函数）
        cv::bilateralFilter(resultROI, finalROI,d, sigmaColor, sigmaSpace);

        // 将结果复制回原图
        finalROI.copyTo(bgrMat(roi));
    }

    AVFrame* faceFrame = adapter->convertMatToFrame(bgrMat);
    faceFrame->pts = frame->pts;

    av_frame_unref(frame);
    av_frame_free(&frame);


    return faceFrame;
}

void FFFaceDetector::setSmoothValue(int value)
{
    smoothValue.store(value);
}

void FFFaceDetector::setWhiteValue(int value)
{
    whiteValue.store(value);
}

