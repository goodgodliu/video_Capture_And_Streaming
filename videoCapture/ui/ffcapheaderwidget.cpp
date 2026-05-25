#include "ffcapheaderwidget.h"

#include<QPainter>
#include<QMouseEvent>
#include"ffcapwindow.h"

FFCapHeaderWidget::FFCapHeaderWidget(QWidget *parent) :
    QWidget(parent)
{
    // 1. 设置窗口标志：无边框
    this->setWindowFlags(windowFlags() | Qt::FramelessWindowHint);
    // 2. 开启鼠标追踪（不需要按下鼠标就能响应移动事件）
    setMouseTracking(true);
}

FFCapHeaderWidget::~FFCapHeaderWidget()
{
}

// 绘制事件：控件需要显示、刷新、更新时自动调用
void FFCapHeaderWidget::paintEvent(QPaintEvent *event)
{
    // 1. 调用父类的绘制（保证控件基础功能正常）
    QWidget::paintEvent(event);

    // 2. 创建画家对象，指定在【当前这个标题栏控件】上画画
    QPainter painter(this);
    // 3. 设置画刷颜色：深灰色 (R=32, G=32, B=32)
    painter.setBrush(QBrush(QColor(32,32,32)));
    // 4. 用上面的颜色，把整个控件区域填满
    painter.fillRect(this->rect(), painter.brush());
}

void FFCapHeaderWidget::mousePressEvent(QMouseEvent *event)
{
    // 只处理【鼠标左键】按下
    if (event->button() == Qt::LeftButton) {
        //鼠标位置 − 窗口左上角位置 = 鼠标在窗口内部的偏移
        dragPos = event->globalPos() - this->parentWidget()->frameGeometry().topLeft(); // 记录鼠标按下时相对窗口左上角的偏移
        initialGeometry = this->parentWidget()->geometry(); // 记录窗口初始几何信息
        // 判断：鼠标当前在哪个边缘/角落（左/右/上/左上角等）
        // 作用：决定等下是拖动窗口，还是缩放窗口
        resizeDir = getResizeDirction(event->pos());
        //这个鼠标事件我处理完了，不用再传给父控件了
        event->accept();
    }
}

void FFCapHeaderWidget::mouseMoveEvent(QMouseEvent *event)
{
    //判断是否按住鼠标左键 只有按住左键时，才执行 拖动 / 缩放
    if (event->buttons() & Qt::LeftButton) {
        FFCapWindow* parentWidget = static_cast<FFCapWindow*>(this->parentWidget());
        // 如果是【普通拖动】（不在边缘，没有缩放窗口）
        if (resizeDir == NODIR && !parentWidget->getMaxSizeFlag()) {
            this->parentWidget()->move(event->globalPos() - dragPos); // 移动窗口
        }
        // 执行【窗口缩放】
        else {
            // 计算鼠标移动了多少（偏移量）
            QPoint delta = event->globalPos() - (dragPos + initialGeometry.topLeft());
            // 新建一个矩形，用于计算鼠标相对于窗口初始位置的偏移
            QRect newGeometry = initialGeometry;
            switch (resizeDir) {
            case TOP:
                // 修改矩形 上边 的 y 坐标
                newGeometry.setTop(newGeometry.top() + delta.y());
                break;
            case LEFT:
                // 修改矩形 左边 的 x 坐标
                newGeometry.setLeft(newGeometry.left() + delta.x());
                break;
            case RIGHT:
                // 修改矩形 右边 的 x 坐标
                newGeometry.setRight(newGeometry.right() + delta.x());
                break;
            case TOP_LEFT:
                newGeometry.setLeft(newGeometry.left() + delta.x());
                newGeometry.setTop(newGeometry.top() + delta.y());
                break;
            case TOP_RIGHT:
                newGeometry.setRight(newGeometry.right() + delta.x());
                newGeometry.setTop(newGeometry.top() + delta.y());
                break;
            default:
                break;
            }
            //定义一个窗口是否进行缩放标志，默认允许缩放窗口true
            bool canResize = true;
            //把 “主窗口” 取出来，存到变量里，方便后面用
            QWidget* parentWidget = this->parentWidget();
            // 【从顶部缩放】时，判断高度是否小于最小高度
            if (resizeDir == TOP && newGeometry.height() < parentWidget->minimumHeight()) {
                // 窗口太小了！强制把顶部位置恢复到“最小高度”对应的位置
                newGeometry.setTop(initialGeometry.top() + initialGeometry.height() - parentWidget->minimumHeight());
                // 禁止继续缩小
                canResize = false;
            }
            // 【从左/右边缩放】时，判断宽度是否小于最小宽度
            else if ((resizeDir == LEFT || resizeDir == RIGHT) && newGeometry.width() < parentWidget->minimumWidth()) {
                if (resizeDir == LEFT) {
                    // 从左边缩太小 → 强制把左边固定到最小宽度位置
                    newGeometry.setLeft(initialGeometry.right() - parentWidget->minimumWidth());
                }
                else {
                    // 从右边缩太小 → 强制把右边固定到最小宽度位置
                    newGeometry.setRight(initialGeometry.left() + parentWidget->minimumWidth());
                }
                // 禁止继续缩小
                canResize = false;
            }
            // 添加左上角缩放最小尺寸判断
            else if (resizeDir == TOP_LEFT) {
                if (newGeometry.width() < parentWidget->minimumWidth()) {
                    newGeometry.setLeft(initialGeometry.right() - parentWidget->minimumWidth());
                    canResize = false;
                }
                if (newGeometry.height() < parentWidget->minimumHeight()) {
                    newGeometry.setTop(initialGeometry.bottom() - parentWidget->minimumHeight());
                    canResize = false;
                }
            }
            // 添加右上角缩放最小尺寸判断
            else if (resizeDir == TOP_RIGHT) {
                if (newGeometry.width() < parentWidget->minimumWidth()) {
                    newGeometry.setRight(initialGeometry.left() + parentWidget->minimumWidth());
                    canResize = false;
                }
                if (newGeometry.height() < parentWidget->minimumHeight()) {
                    newGeometry.setTop(initialGeometry.bottom() - parentWidget->minimumHeight());
                    canResize = false;
                }
            }

            //如果进行缩放
            if (canResize) {
                // 给主窗口设置新的矩形区域（位置+宽高）
                parentWidget->setGeometry(newGeometry);
            }
        }
    }
    // 没有按住鼠标左键 → 只切换鼠标样式
    else {
        // 1. 获取当前鼠标在标题栏的哪个区域：中间/上边缘/左边缘/右边缘/左上角/右上角
        int dir= getResizeDirction(event->pos());
        switch (dir) {
        case TOP:
            // 鼠标在上边缘 → 显示【上下缩放箭头】
            setCursor(Qt::SizeVerCursor);
            break;
        case LEFT:
            // 鼠标在左边缘 → 显示【左右缩放箭头】
            setCursor(Qt::SizeHorCursor);
            break;
        case RIGHT:
            setCursor(Qt::SizeHorCursor);
            break;
        case TOP_LEFT:
            // 鼠标在左上角 → 显示【斜角缩放箭头】
            setCursor(Qt::SizeFDiagCursor);
            break;
        case TOP_RIGHT:
            // 鼠标在右上角 → 显示【斜角缩放箭头】
            setCursor(Qt::SizeBDiagCursor);
            break;
        default:
            // 鼠标在中间普通区域 → 显示【正常箭头】
            setCursor(Qt::ArrowCursor);
            break;
        }
        // 调用父类的鼠标移动事件（Qt标准写法，保证事件正常传递）
        QWidget::mouseMoveEvent(event);
    }
}

void FFCapHeaderWidget::mouseReleaseEvent(QMouseEvent *event)
{
    // 判断：松开的是不是【鼠标左键】
    if (event->button() == Qt::LeftButton) {
        // 把缩放方向重置为“无方向”
        resizeDir = NODIR;
        // 把鼠标图标恢复成【普通箭头】
        setCursor(Qt::ArrowCursor);
    }
}

// 功能：传入鼠标坐标 pos，判断应该往哪个方向缩放窗口
int FFCapHeaderWidget::getResizeDirction(const QPoint &pos)
{
    // 1. 默认值：没有任何缩放方向（正常状态）
    enum ResizeDir ret = NODIR;
    // 鼠标在图像【左边缘5像素内】→ 判定为左边缘缩放
    if (pos.x() < BORDER_WIDTH) {
        ret = LEFT;
    }
    // 鼠标在【右边缘5像素内】→ 判定为右边缘缩放
    else if (pos.x() > width() - BORDER_WIDTH) {
        ret = RIGHT;
    }
    // 判断【上边缘】：鼠标 y 坐标 < 边缘宽度 → 上侧缩放
    else if (pos.y() < BORDER_WIDTH) {
        ret = TOP;
    }

    // 5. 判断【左上角】：同时满足 左边缘 + 上边缘 → 左上角缩放
    if(pos.x() < BORDER_WIDTH && pos.y() < BORDER_WIDTH){
        ret = TOP_LEFT;
    }
    // 6. 判断【右上角】：同时满足 右边缘 + 上边缘 → 右上角缩放
    else if(pos.x() > width() - BORDER_WIDTH && pos.y() < BORDER_WIDTH){
        ret = TOP_RIGHT;
    }
    return ret;
}
