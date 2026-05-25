#ifndef FFCapHeaderWidget_H
#define FFCapHeaderWidget_H

#include <QWidget>
#include <QMouseEvent>
#include <QPainter>

// Qt UI 命名空间前置声明（Qt Designer 生成界面默认格式）
QT_BEGIN_NAMESPACE
namespace Ui { class FFCapHeaderWidget; }
QT_END_NAMESPACE


/**
 * @brief 自定义窗口标题栏控件类
 * 实现功能：无边框窗口的拖动、窗口边缘缩放、自定义标题栏背景绘制
 * 父类：QWidget
 */
class FFCapHeaderWidget : public QWidget
{
    Q_OBJECT

public:
    FFCapHeaderWidget(QWidget *parent = nullptr);
    ~FFCapHeaderWidget();

protected:
    // 重写绘制事件：控件需要显示、刷新、更新时自动调用
    void paintEvent(QPaintEvent *event) override;
    // 重写鼠标按下事件：记录拖动起始位置、窗口初始大小、缩放方向
    void mousePressEvent(QMouseEvent *event) override;
    // 重写鼠标移动事件：实现窗口拖动 + 窗口缩放 + 鼠标样式切换
    void mouseMoveEvent(QMouseEvent *event) override;
    // 重写鼠标释放事件：重置缩放状态、恢复默认鼠标样式
    void mouseReleaseEvent(QMouseEvent *event) override;
private:
    /**
     * @brief 获取鼠标当前位置对应的窗口缩放方向
     * @param pos 鼠标相对于当前控件的坐标
     * @return 缩放方向值（上下左右/四角/无方向）
     */
    int getResizeDirction(const QPoint &pos);
private:
    QPoint  dragPos;            // 鼠标拖动时的起始偏移点（用于窗口拖动）
    QRect   initialGeometry;   // 鼠标按下时父窗口的原始位置与大小（缩放基准）
    int     resizeDir;         // 当前窗口缩放方向（枚举值：上/左/右/左上/右上等）
};
#endif // FFCapHeaderWidget_H
