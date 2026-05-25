#include "ffrenderwidget.h"
#include"filter/ffvfilter.h"
#include"ffcapwindow.h"

#ifndef RESIZE_DIR
#define RESIZE_DIR
enum ResizeDir {
    NODIR,
    TOP,
    BOTTOM,
    LEFT,
    RIGHT,
    BOTTOM_LEFT,
    BOTTOM_RIGHT,
    TOP_LEFT,
    TOP_RIGHT
};
#endif

#define BORDER_WIDTH 5
#define WIDTH 1920
#define HEIGHT 1080


FFRenderWidget::FFRenderWidget(FFVFilter* vFilter_, int type_, QWidget *parent) :
    QWidget(parent),type(type_),vFilter(vFilter_)
{
    // 1. 创建 OpenGL 视频渲染器（真正显示画面的控件）
    glRenderWidget = new FFGLRenderWidget(this);
    // 2. 创建垂直布局，把渲染器塞进当前窗口
    layout = new QVBoxLayout(this);
    layout->setContentsMargins(1, 1, 1, 1); // 内边距 1 像素（细边框）
    layout->setSpacing(0);                  // 控件之间无空隙
    layout->addWidget(glRenderWidget);      // 把渲染器添加到布局

    // 3. 设置窗口样式：无标题栏 + 鼠标实时追踪
    this->setWindowFlags(windowFlags() | Qt::FramelessWindowHint);
    setMouseTracking(true);
    glRenderWidget->setMouseTracking(true);

    // 4. 初始化窗口大小、最小大小、移动权限
    resize(400,300);            // 默认窗口大小 400x300
    setMinimumSize(100,100);    // 最小不能小于 100x100
    moveFlag = true;            // 允许窗口拖拽移动
    stackNumber = 1;            // 窗口层级默认为1

    // 5. 计算窗口在标准分辨率(1920x1080)下的位置 & 同步给滤镜
    calcPos();
    setFilterPos(overlayX,overlayY,overlayW,overlayH);

    // 6. 向上找3层父窗口，拿到顶层容器窗口（用于层级管理）
    if(parentWidget()->parentWidget()->parentWidget() != nullptr){
        capWindow = static_cast<FFCapWindow*>(parentWidget()->parentWidget()->parentWidget());
    }
}

FFRenderWidget::~FFRenderWidget()
{
}

bool FFRenderWidget::getMoveFlag(){
    return moveFlag;
}

void FFRenderWidget::setMoveFlag(bool flag){
    moveFlag = flag;
}


void FFRenderWidget::setYUVData(AVFrame *frame)
{
    glRenderWidget->setYUVData(frame);
}

void FFRenderWidget::setYUVData(uint8_t *yData, uint8_t *uData, uint8_t *vData, int width, int height)
{
    glRenderWidget->setYUVData(yData,uData,vData,width,height);
}

// 鼠标按下事件（重写Qt 自带虚函数，按下鼠标自动调用）
void FFRenderWidget::mousePressEvent(QMouseEvent *event)
{
    // 1. 只处理【鼠标左键】按下
    if (event->button() == Qt::LeftButton) {
        // 2. 把当前窗口提升到最顶层显示
        this->raise();
        // 3. 如果父窗口存在，让父窗口统一调整层级（保证点谁谁在最上面）
        if(capWindow){
            capWindow->adjustStatckNumber(type);
        }
        dragPos = event->globalPos() - frameGeometry().topLeft(); // 记录鼠标按下时相对窗口左上角的偏移
        initialGeometry = this->geometry(); // 记录窗口初始几何信息
        resizeDir = getResizeDirction(event->pos()); //判断鼠标按在了哪个边缘/角落（决定是拖拽还是缩放）
        // 告诉Qt：这个事件我已经处理完了，不用再传给父控件
        event->accept();
    }
}

void FFRenderWidget::mouseMoveEvent(QMouseEvent *event)
{
    // 情况1：按住鼠标左键移动 → 执行拖拽/缩放
    if (event->buttons() & Qt::LeftButton) {
        // 调整窗口层级，保证当前窗口在最上方显示
        if(capWindow){
            capWindow->adjustStatckNumber(type);
        }
        // 标记窗口可移动
        moveFlag = true;
        // 分支A：无缩放方向 → 窗口拖拽移动
        if (resizeDir == NODIR) {
            this->move(event->globalPos() - dragPos); // 移动窗口
        }
        // 分支B：有缩放方向 → 窗口共有8方向可以缩放
        else{
            // 计算鼠标相对于窗口初始位置的偏移量
            QPoint delta = event->globalPos() - (dragPos + initialGeometry.topLeft());
            // 计算鼠标相对于窗口初始位置的偏移
            QRect newGeometry = initialGeometry;
            switch (resizeDir) {
            case TOP:
                newGeometry.setTop(newGeometry.top() + delta.y());
                break;
            case BOTTOM:
                newGeometry.setBottom(newGeometry.bottom() + delta.y());
                break;
            case LEFT:
                newGeometry.setLeft(newGeometry.left() + delta.x());
                break;
            case RIGHT:
                newGeometry.setRight(newGeometry.right() + delta.x());
                break;
            case BOTTOM_LEFT:
                newGeometry.setLeft(newGeometry.left() + delta.x());
                newGeometry.setBottom(newGeometry.bottom() + delta.y());
                break;
            case BOTTOM_RIGHT:
                newGeometry.setRight(newGeometry.right() + delta.x());
                newGeometry.setBottom(newGeometry.bottom() + delta.y());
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

            //是否进行缩放标志，默认初始化为true
            bool canResize = true;
            // 上下缩放时, 限制最小高度
            if ((resizeDir == TOP || resizeDir == BOTTOM)&& newGeometry.height() - 2 < this->minimumHeight()) {
                // 强制把窗口恢复到最小高度
                newGeometry.setTop(initialGeometry.top() + initialGeometry.height() - this->minimumHeight());
                //将是否进行缩放标志调整为否
                canResize = false;
            }
            // 左右缩放 → 限制【最小宽度】
            else if ((resizeDir == LEFT || resizeDir == RIGHT) && newGeometry.width() - 2 < this->minimumWidth()) {
                if (resizeDir == LEFT) {
                    newGeometry.setLeft(initialGeometry.right() - this->minimumWidth());
                }
                else {
                    newGeometry.setRight(initialGeometry.left() + this->minimumWidth());
                }
                canResize = false;
            }
            // 添加左下角缩放最小尺寸判断
            else if (resizeDir == BOTTOM_LEFT) {
                if (newGeometry.width() - 2 < this->minimumWidth()) {
                    newGeometry.setLeft(initialGeometry.right() - this->minimumWidth());
                    canResize = false;
                }
                if (newGeometry.height() - 2 < this->minimumHeight()) {
                    newGeometry.setBottom(initialGeometry.top() + this->minimumHeight());
                    canResize = false;
                }
            }
            // 添加右下角缩放最小尺寸判断
            else if (resizeDir == BOTTOM_RIGHT) {
                if (newGeometry.width() - 2 < this->minimumWidth()) {
                    newGeometry.setRight(initialGeometry.left() + this->minimumWidth());
                    canResize = false;
                }
                if (newGeometry.height() - 2< this->minimumHeight()) {
                    newGeometry.setBottom(initialGeometry.top() + this->minimumHeight());
                    canResize = false;
                }
            }
            // 添加左上角缩放最小尺寸判断
            else if (resizeDir == TOP_LEFT) {
                if (newGeometry.width() - 2 < this->minimumWidth()) {
                    newGeometry.setLeft(initialGeometry.right() - this->minimumWidth());
                    canResize = false;
                }
                if (newGeometry.height() - 2 < this->minimumHeight()) {
                    newGeometry.setTop(initialGeometry.bottom() - this->minimumHeight());
                    canResize = false;
                }
            }
            // 添加右上角缩放最小尺寸判断
            else if (resizeDir == TOP_RIGHT) {
                if (newGeometry.width() - 2 < this->minimumWidth()) {
                    newGeometry.setRight(initialGeometry.left() + this->minimumWidth());
                    canResize = false;
                }
                if (newGeometry.height() - 2< this->minimumHeight()) {
                    newGeometry.setTop(initialGeometry.bottom() - this->minimumHeight());
                    canResize = false;
                }
            }

            // 是否进行缩放标志为true：应用新的窗口大小并刷新界面
            if (canResize) {
                // 设置窗口新的位置和大小
                this->setGeometry(newGeometry);
                // 强制刷新界面，立即显示新大小
                this->update();
            }
        }

        //更新overlay位置 窗口位置/大小变化后：重新计算坐标并同步给滤镜
        calcPos();
        setFilterPos(overlayX,overlayY,overlayW,overlayH);
    }
    // 情况2：未按住左键 → 仅切换鼠标光标样式
    else {
        int dir = getResizeDirction(event->pos());
        switch (dir) {
        case TOP:
        case BOTTOM:
            setCursor(Qt::SizeVerCursor); // 上下缩放光标
            break;
        case LEFT:
        case RIGHT:
            setCursor(Qt::SizeHorCursor); // 左右缩放光标
            break;
        case BOTTOM_LEFT:
            setCursor(Qt::SizeBDiagCursor);
            break;
        case BOTTOM_RIGHT:
            setCursor(Qt::SizeFDiagCursor);
            break;
        case TOP_LEFT:
            setCursor(Qt::SizeFDiagCursor);
            break;
        case TOP_RIGHT:
            setCursor(Qt::SizeBDiagCursor);
            break;
        default:
            setCursor(Qt::ArrowCursor); // 默认箭头光标
            break;
        }
        // 调用基类事件处理
        QWidget::mouseMoveEvent(event);
    }
}

void FFRenderWidget::mouseReleaseEvent(QMouseEvent *event)
{

    if (event->button() == Qt::LeftButton) {
        //设为不缩放状态
        resizeDir = NODIR;
        // 使用默认箭头光标
        setCursor(Qt::ArrowCursor);
    }
}

void FFRenderWidget::paintEvent(QPaintEvent *event) {
    QWidget::paintEvent(event);  // 先绘制父部件内容

    // 2. 创建画家对象，在当前窗口(this)上画画
    QPainter painter(this);
    // 开启抗锯齿：让边框线条更平滑，不锯齿
    painter.setRenderHint(QPainter::Antialiasing, true);
    QPen pen;
    // 画笔宽度 = 1 像素
    pen.setWidth(1);

    // 判断：鼠标是否悬浮在窗口上
    if (isFoucs) {
        pen.setColor(QColor(0,255,0));  // 悬停时绿色边框
    }
    else {
        pen.setColor(QColor(255,0,0));  // 不在窗口上 → 红色边框
    }
    //把设置好的画笔交给画家对象
    painter.setPen(pen);
    // 沿着窗口边缘，画一个矩形边框
    painter.drawRect(this->rect());

}
void FFRenderWidget::enterEvent(QEvent *event)
{
    //    std::cout << "enterEvent" << std::endl;
    // 标记：鼠标现在在窗口上
    isFoucs = true;
    // 强制重绘窗口 → 让 paintEvent 画绿色边框
    update();
    // 调用父类默认处理（保证Qt正常事件流程）
    QWidget::enterEvent(event);
}

void FFRenderWidget::leaveEvent(QEvent *event)
{
    // 标记：鼠标已经离开窗口
    isFoucs = false;
    // 强制重绘 → paintEvent 画红色边框
    update();
    // 调用父类默认处理
    QWidget::leaveEvent(event);
}

int FFRenderWidget::getResizeDirction(const QPoint &pos)
{
    // 1. 默认：不缩放
    enum ResizeDir ret = NODIR;
    // 2. 判断 4 条边（单一边缘）
    if (pos.x() < BORDER_WIDTH) {
        ret = LEFT;
    }
    else if (pos.x() > width() - BORDER_WIDTH) {
        ret = RIGHT;
    }
    else if (pos.y() < BORDER_WIDTH) {
        ret = TOP;
    }
    else if (pos.y() > height() - BORDER_WIDTH) {
        ret = BOTTOM;
    }

    // 3. 判断 4 个角落（X+Y 同时在边缘）
    if(pos.x() < BORDER_WIDTH && pos.y() > height() - BORDER_WIDTH){
        ret = BOTTOM_LEFT;
    }

    else if(pos.x() > width() - BORDER_WIDTH && pos.y() > height() - BORDER_WIDTH){
        ret = BOTTOM_RIGHT;
    }
    if(pos.x() < BORDER_WIDTH && pos.y() < BORDER_WIDTH){
        ret = TOP_LEFT;
    }
    else if(pos.x() > width() - BORDER_WIDTH && pos.y() < BORDER_WIDTH){
        ret = TOP_RIGHT;
    }

    return ret;
}

// 设置滤镜的叠加层位置（同步窗口坐标给滤镜）
void FFRenderWidget::setFilterPos(int x, int y, int w, int h)
{
    std::lock_guard<std::mutex>lock(mutex);
    // 2. 如果滤镜对象有效（不为空）
    if(vFilter){
        // 3. 先保存到本类的成员变量（记录位置）
        overlayX = x;
        overlayY = y;
        overlayW = w;
        overlayH = h;
        // 4. 再把位置传给滤镜，让滤镜生效
        vFilter->setOverlayPos(x,y,w,h);
    }
}

// 获取滤镜的叠加层位置
void FFRenderWidget::getOverlayPos(int *x, int *y, int *w, int *h)
{
    std::lock_guard<std::mutex>lock(mutex);
    *x = overlayX;
    *y = overlayY;
    *w= overlayW;
    *h = overlayH;
}

// 把「当前小窗口在父窗口里的位置 / 大小」，换算成「1920×1080 标准分辨率坐标」
void FFRenderWidget::calcPos()
{
    // 如果没有父窗口，直接退出（无法计算）
    if (parentWidget() == nullptr) {
        return;
    }

    // 获取父控件的几何信息（位置+尺寸）
    QRect parentRect = parentWidget()->geometry();

    // 确保父控件尺寸有效
    if (parentRect.width() <= 0 || parentRect.height() <= 0) {
        return;
    }

    // 获取当前控件在父控件中的位置（左上角坐标）
    QPoint posInParent = this->mapToParent(QPoint(0, 0));

    // 获取当前控件的尺寸
    QSize widgetSize = this->size();

    // 计算位置百分比并转换为参考分辨率下的坐标
    double xPercent = static_cast<double>(posInParent.x()) / parentRect.width();
    double yPercent = static_cast<double>(posInParent.y()) / parentRect.height();
    overlayX = static_cast<int>(xPercent * WIDTH);
    overlayY = static_cast<int>(yPercent * HEIGHT);

    // 计算尺寸百分比并转换
    double widthPercent = static_cast<double>(widgetSize.width()) / parentRect.width();
    double heightPercent = static_cast<double>(widgetSize.height()) / parentRect.height();
    overlayW = static_cast<int>(widthPercent * WIDTH);
    overlayH = static_cast<int>(heightPercent * HEIGHT);
}

void FFRenderWidget::setStackNumber(int number)
{
    std::lock_guard<std::mutex>lock(mutex);
    stackNumber = number;

}

int FFRenderWidget::getStackNumber()
{
    return stackNumber;
}

int FFRenderWidget::getType()
{
    return type;
}

