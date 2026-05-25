#ifndef FFCAPWINDOW_H
#define FFCAPWINDOW_H

#include <QWidget>
#include <QMouseEvent>
#include <QPainter>
#include<QSet>
#include<QBoxLayout>
#include<QFileDialog>
#include<mutex>
#include<QTimer>
#include<QThread>

QT_BEGIN_NAMESPACE
namespace Ui { class FFCapWindow; }
QT_END_NAMESPACE

#ifndef RESIZE_DIR
#define RESIZE_DIR
enum ResizeDir {
    NODIR,          // 0 - 无方向（不缩放）
    TOP,            // 1 - 上边缘
    BOTTOM,         // 2 - 下边缘
    LEFT,           // 3 - 左边缘
    RIGHT,          // 4 - 右边缘
    BOTTOM_LEFT,    // 5 - 左下角
    BOTTOM_RIGHT,   // 6 - 右下角
    TOP_LEFT,       // 7 - 左上角
    TOP_RIGHT       // 8 - 右上角
};
#endif

//鼠标距离控件边缘 ≤ 5 像素时，判定为 “可以缩放窗口”
const int BORDER_WIDTH = 5;

class AVFrame;
class FFRenderWidget;
class FFVFilter;
class FFVRender;
class FFCaptureContext;
class FFEventQueue;

/**
 * @brief FFCapWindow 录屏推流主窗口类
 * 功能：实现无边框窗口拖动缩放、音视频源管理、渲染控制、UI交互
 * 继承自QWidget，是整个录屏推流工具的主界面
 */
class FFCapWindow : public QWidget
{
    Q_OBJECT

public:
    /**
     * @brief 构造函数
     * @param parent 父窗口指针
     */
    FFCapWindow(QWidget *parent = nullptr);
    virtual ~FFCapWindow() override;

    /**
     * @brief 获取窗口是否最大化标记
     * @return 最大化返回true，否则false
     */
    bool getMaxSizeFlag();

    void setVFilter(FFVFilter* vFilter);

    void setVRender(FFVRender* vRender_);

    void init(FFCaptureContext* captureCtx_);
    /**
     * @brief 调整渲染图层层级
     * @param type 渲染源类型（摄像头/屏幕/视频）
     */
    void adjustStatckNumber(int type);

public slots:
    //接收屏幕采集帧并渲染
    void sendScreenFrame(AVFrame*frame);
    //接收摄像头采集帧并渲染
    void sendCameraFrame(AVFrame* frame);
    //接收本地视频帧并渲染
    void sendVideoFrame(AVFrame* frame);
    //查看视频是否准备就绪
    bool peekVideoReady();
    /**
     * @brief 获取指定渲染源的叠加位置和大小
     * @param x 输出横坐标
     * @param y 输出纵坐标
     * @param w 输出宽度
     * @param h 输出高度
     * @param type 渲染源类型
     */
    void getOverlayPos(int *x,int *y,int *w,int *h,int type);
    /**
     * @brief 获取所有渲染源的层级编号
     * @return 层级编号数组引用
     */
    const std::vector<int>& getOverlayNumbers();
    /**
     * @brief 设置采集进度时间（显示在UI上）
     * @param seconds 秒数
     */
    void setCaptureProcessTime(int64_t seconds);

protected:
    //重绘事件（绘制窗口背景）
    void paintEvent(QPaintEvent *event) override;
    //鼠标按下事件（处理窗口拖动、缩放起始）
    void mousePressEvent(QMouseEvent *event) override;
    //鼠标移动事件（处理窗口拖动、实时缩放）
    void mouseMoveEvent(QMouseEvent *event) override;
    //鼠标释放事件（结束缩放、重置状态）
    void mouseReleaseEvent(QMouseEvent *event) override;
    //窗口大小变化事件（同步缩放子渲染控件）
    void resizeEvent(QResizeEvent *event)override;
private slots:
    // ========== 窗口控制按钮 ==========
    void on_closeBtn_clicked();     // 关闭按钮点击
    void on_maximizeBtn_clicked();  // 最大化按钮点击
    void on_minimizeBtn_clicked();  // 最小化按钮点击

    // ========== 采集控制按钮 ==========
    void on_startBtn_clicked();                     // 开始/暂停按钮点击
    // ========== 视频源选择 ==========
    // 摄像头开关
    void on_cameraCheckBox_toggled(bool checked);

    // 摄像头设备切换
    void on_cameraComboBox_currentIndexChanged(int index);
    // 屏幕录制开关
    void on_screenCheckBox_toggled(bool checked);
    // 本地视频开关
    void on_videoCheckBox_toggled(bool checked);
    // ========== 音频源选择 ==========
    // 麦克风开关
    void on_microphoneCheckBox_toggled(bool checked);
    // 系统音频开关
    void on_audioCheckBox_toggled(bool checked);
    // 停止按钮点击
    void on_stopBtn_clicked();

    // ========== 美颜与音量调节 ==========
    // 美颜开关
    void on_beautyCheckBox_toggled(bool checked);
    // 麦克风音量
    void on_microphoneVlomeSlider_valueChanged(int value);
    // 磨皮强度
    void on_smoothSlider_valueChanged(int value);
    // 美白强度
    void on_whiteSlider_valueChanged(int value);
    // 系统音量
    void on_audioVolumeSlider_valueChanged(int value);

private:
    /**
     * @brief 获取鼠标所在的缩放方向
     * @param pos 鼠标坐标
     * @return 方向枚举值
     */
    enum ResizeDir getResizeDirction(const QPoint &pos);
    /**
     * @brief 缩放子渲染控件（跟随窗口大小变化）
     * @param pChildWidget 子控件指针
     */
    void resizeChildWidget(FFRenderWidget* pChildWidget);
    /**
     * @brief 计算子控件比例（用于自适应缩放）
     * @param pChildWidget 子控件指针
     */
    void calcChildWidget(FFRenderWidget* pChildWidget);
    //设置两个渲染控件的层级顺序
    void setStackOrder(FFRenderWidget* widget1,FFRenderWidget* widget2);
    // 获取各渲染源的叠加位置（内部使用）
    void getCameraOverlayPos(int *x,int *y,int *w,int *h);
    void getScreenOverlayPos(int *x,int *y,int *w,int *h);
    void getVideoOverlayPos(int *x,int *y,int *w,int *h);
    /**
     * @brief 临时禁用UI控件，防止重复点击
     * @param widget 目标控件
     */
    void changeUIState(QWidget *widget);
    /**
     * @brief 更新暂停/播放按钮UI显示
     * @param pause 是否暂停
     */
    void setPauseUI(bool pause);
private:    
    Ui::FFCapWindow *ui;               // UI对象指针
    QPoint dragPos;                    // 窗口拖动起始位置
    QRect initialGeometry;             // 窗口缩放初始大小
    enum ResizeDir resizeDir;          // 当前窗口缩放方向
    bool pauseFlag = true;             // 暂停标记

    FFRenderWidget* cameraWidget = nullptr;   // 摄像头渲染控件
    FFRenderWidget* screenWidget = nullptr;   // 屏幕录制渲染控件
    FFRenderWidget* videoWidget = nullptr;    // 本地视频渲染控件

    FFVRender* vRender = nullptr;      // 视频渲染核心
    bool maxSizeFlag = false;          // 窗口最大化标记
    FFVFilter* vFilter = nullptr;      // 视频滤镜（美颜）

    QSet<FFRenderWidget*>renderWidgetSet;    // 管理所有渲染控件
    FFCaptureContext* captureCtx = nullptr;   // 采集上下文
    FFEventQueue* evQueue = nullptr;         // 事件队列（异步指令）

    std::mutex mutex;                  // 线程互斥锁
    std::vector<int>overlayNumbers;    // 渲染控件层级数组,优先级[0]>[1]>[2]
    bool startFlag = false;            // 采集启动标记

};
#endif // FFCAPWINDOW_H
