#ifndef FFRenderWidget_H
#define FFRenderWidget_H

#include <QWidget>
#include <QMouseEvent>
#include <QPainter>
#include<QFrame>
#include<QVBoxLayout>
#include<QHash>
#include<mutex>

#include"opengl/ffglrenderwidget.h"

class FFVFilter;
class FFCapWindow;

/**
 * @brief FFRenderWidget 视频渲染控件
 * 功能：基于OpenGL的视频画面渲染 + 鼠标拖拽缩放 + 滤镜位置同步
 * 用途：用于视频预览、画中画、滤镜窗口等可交互渲染区域
 */
class FFRenderWidget : public QWidget
{
    Q_OBJECT

public:
    /**
     * @brief 构造函数
     * @param vFilter_ 关联的视频滤镜对象（用于同步位置尺寸）
     * @param type 控件类型标识（区分不同用途的渲染窗口）
     * @param parent 父窗口
     */
    FFRenderWidget(FFVFilter* vFilter_,int type,QWidget *parent = nullptr);
    virtual ~FFRenderWidget() override;

    // 获取窗口是否移动
    bool getMoveFlag();
    // 设置窗口是否移动
    void setMoveFlag(bool flag);
    // 设置滤镜的位置和尺寸（同步给滤镜对象）
    void setFilterPos(int x,int y,int w,int h);
    // 获取当前渲染层在1920*1080分辨率下的坐标尺寸
    void getOverlayPos(int *x,int *y,int *w,int *h);
    // 计算当前窗口在父窗口中的相对位置，并映射到1920*1080标准分辨率
    void calcPos();

    // 设置窗口层级（用于多窗口堆叠显示）
    void setStackNumber(int number);
    // 获取窗口层级（用于多窗口堆叠显示）
    int getStackNumber();
    // 获取控件类型标识
    int getType();
public slots:
    //渲染接口：传入AVFrame格式的YUV数据
    void setYUVData(AVFrame*frame);
    //渲染接口：直接传入Y/U/V三个分量数据
    void setYUVData(uint8_t *yData, uint8_t *uData, uint8_t *vData, int width, int height);

public:
    double xRatio;      // X坐标比例
    double yRatio;      // Y坐标比例
    double widthRatio;  // 宽度比例
    double heightRatio; // 高度比例
protected:
    // ==================== 鼠标事件重写 ====================
    // 鼠标按下：记录起始位置、判断缩放方向
    void mousePressEvent(QMouseEvent *event) override;
    // 鼠标移动：实现窗口拖拽、边缘缩放、光标样式切换
    void mouseMoveEvent(QMouseEvent *event) override;
    // 鼠标释放：重置缩放状态
    void mouseReleaseEvent(QMouseEvent *event) override;
    // 绘制事件：绘制边框高亮效果
    void paintEvent(QPaintEvent* event)override;

    // 鼠标离开控件区域
    void enterEvent(QEvent*event)override;
    // 鼠标离开控件区域
    void leaveEvent(QEvent*event)override;
private:
    /**
     * @brief 判断鼠标在窗口的哪个边缘（用于8方向缩放）
     * @return 缩放方向枚举值
     */
    int getResizeDirction(const QPoint &pos);
    FFGLRenderWidget* glRenderWidget = nullptr; // OpenGL实际渲染控件

private:
    // ==================== 基础属性 ====================
    int type = 0;               // 控件类型
    QPoint dragPos;             // 拖拽起始点（鼠标相对窗口左上角）
    QRect initialGeometry;      // 缩放前窗口原始大小
    int resizeDir;              // 缩放方向（8个方向+无方向）
    bool startFlag = true;      // 初始化标记

    bool isFoucs = false;       // 是否鼠标悬浮（聚焦）
    bool moveFlag ;             // 是否允许移动窗口
    QVBoxLayout* layout = nullptr;  // 布局管理器

    // ==================== 滤镜与坐标同步 ====================
    FFVFilter* vFilter = nullptr;   // 关联的滤镜对象
    int overlayX;                  // 标准分辨率下的X
    int overlayY;                  // 标准分辨率下的Y
    int overlayW;                  // 标准分辨率下的宽度
    int overlayH;                  // 标准分辨率下的高度

    // ==================== 层级与窗口管理 ====================
    int stackNumber = 0;           // 窗口堆叠层级
    std::mutex mutex;              // 线程安全锁（保护坐标/层级数据）
    FFCapWindow* capWindow = nullptr;  // 父容器窗口

};
#endif // FFRenderWidget_H
