#include "ffcapwindow.h"
#include "ui_ffcapwindow.h"
#include "filter/ffvfilter.h"
#include"capture/ffcapturecontext.h"
#include"ffrenderwidget.h"
#include"render./ffvrender.h"
#include"event/ffstartevent.h"
#include"queue/ffeventqueue.h"
#include"event/ffpauseevent.h"
#include"event/ffopensourceevent.h"
#include"event/ffclosesourceevent.h"
#include"event/ffstopevent.h"
#include"thread/ffopensourcethread.h"
#include"event/ffbeautyevent.h"
#include"event/ffvolumeevent.h"
#include"capture/ffcaptureutil.h"

using namespace FFCaptureContextType;
FFCapWindow::FFCapWindow(QWidget *parent):
    QWidget(parent),            // 调用父类 QWidget 构造函数
    ui(new Ui::FFCapWindow)     // 创建 UI 对象（Qt Designer 画的界面）
{
    // 单例模式：获取全局唯一的事件队列实例
    evQueue = &FFEventQueue::getInstance();
    // 把 Qt Designer 画的界面加载到窗口里
    ui->setupUi(this);
    // 设置窗口为【无边框窗口】（去掉系统自带的标题栏）
    this->setWindowFlags(windowFlags() | Qt::FramelessWindowHint);
    // 开启鼠标跟踪：鼠标移动时，即使不按左键，也能触发 mouseMoveEvent
    setMouseTracking(true);
    // 设置窗口最小大小：不能缩得比 1000x800 更小
    setMinimumSize(1000,800);
    // 初始窗口大小 = 1000x800
    resize(1000,800);
    // 调整 overlayNumbers 大小为 3，初始值全设为 -1（代表无画面）
    overlayNumbers.resize(3,-1);
}

FFCapWindow::~FFCapWindow()
{
    delete ui;
}

//返回是否窗口最大化标志
bool FFCapWindow::getMaxSizeFlag()
{
    return maxSizeFlag;
}
//设置视频滤镜
void FFCapWindow::setVFilter(FFVFilter *vFilter)
{
    this->vFilter = vFilter;
}

void FFCapWindow::setVRender(FFVRender *vRender_)
{
    vRender = vRender_;
}
// 根据传入的画面类型（摄像头 / 屏幕 / 视频），自动调用对应的函数，返回该画面的位置和大小（x,y,w,h）
void FFCapWindow::getOverlayPos(int *x, int *y, int *w, int *h, int type)
{
    switch (type) {
    case CAMERA:
        getCameraOverlayPos(x,y,w,h);
        break;
    case SCREEN:
        getScreenOverlayPos(x,y,w,h);
        break;
    case VIDEO:
        getVideoOverlayPos(x,y,w,h);
        break;
    default:
        break;
    }
}

//安全获取摄像头画面的 位置 (x,y) 和 大小 (w,h)
void FFCapWindow::getCameraOverlayPos(int *x, int *y, int *w, int *h)
{
    std::lock_guard<std::mutex> lock(mutex);
    if(cameraWidget){
        cameraWidget->getOverlayPos(x,y,w,h);
    }
    else{
        *x = *y = *w = *h = 0;
    }
}
//安全获取屏幕输入源画面的 位置 (x,y) 和 大小 (w,h)
void FFCapWindow::getScreenOverlayPos(int *x, int *y, int *w, int *h)
{
    std::lock_guard<std::mutex> lock(mutex);
    if(screenWidget){
        screenWidget->getOverlayPos(x,y,w,h);
    }
    else{
        *x = *y = *w = *h = 0;
    }
}
//安全获取视频文件源画面的 位置 (x,y) 和 大小 (w,h)
void FFCapWindow::getVideoOverlayPos(int *x, int *y, int *w, int *h)
{
    std::lock_guard<std::mutex> lock(mutex);
    if(videoWidget){
        videoWidget->getOverlayPos(x,y,w,h);
    }
    else{
        *x = *y = *w = *h = 0;
    }
}

void FFCapWindow::changeUIState(QWidget *widget)
{
    widget->setEnabled(false);

    //Qt 单次定时器 0.2 秒后自动恢复启用
    QTimer::singleShot(200,[widget](){
        widget->setEnabled(true);
    });
}

void FFCapWindow::setPauseUI(bool pause)
{
    // 索引 0：开始按钮样式（显示 start.svg）
    // 索引 1：暂停按钮样式（显示 pause.svg）
    static const QString captureBtnStyle[2] =
    {
        "QPushButton{background-image:url(:/image/start.svg);background-repeat:no-repeat;background-position:center; border:none;}"
        "QPushButton:hover{background-color:#2B2B2B;}",

        "QPushButton{background-image:url(:/image/pause.svg);background-repeat:no-repeat;background-position:center; border:none;}"
        "QPushButton:hover{background-color:#2B2B2B;}",
    };
    // 根据 pause 值切换按钮图片
    ui->startBtn->setStyleSheet(captureBtnStyle[pause]);

    changeUIState(ui->startBtn);
    changeUIState(ui->stopBtn);
}

void FFCapWindow::init(FFCaptureContext *captureCtx_)
{
    captureCtx = captureCtx_;
}

bool FFCapWindow::peekVideoReady()
{
    return vRender->peekReadyFlag();
}
//接收摄像头采集帧并渲染
void FFCapWindow::sendCameraFrame(AVFrame *frame)
{
    if(cameraWidget){
        cameraWidget->setYUVData(frame);
    }
    else{
        av_frame_unref(frame);
        av_frame_free(&frame);
    }
}

void FFCapWindow::sendVideoFrame(AVFrame *frame)
{
    if(videoWidget){
        videoWidget->setYUVData(frame);
    }
    else{
        av_frame_unref(frame);
        av_frame_free(&frame);
    }
}
//接收屏幕采集帧并渲染
void FFCapWindow::sendScreenFrame(AVFrame *frame)
{
    if(screenWidget){
        screenWidget->setYUVData(frame);
    }
    else{
        av_frame_unref(frame);
        av_frame_free(&frame);
    }
}

//整个窗口背景 设置成 统一的深灰色 #272A33
void FFCapWindow::paintEvent(QPaintEvent *event)
{
    QWidget::paintEvent(event);

    //创建画家对象
    QPainter painter(this);
    //设置画刷颜色
    painter.setBrush(QBrush(QColor("#272A33")));
    //用画刷颜色填满整个窗口区域
    painter.fillRect(this->rect(), painter.brush());
}
//鼠标按下事件（处理窗口拖动、缩放起始）
void FFCapWindow::mousePressEvent(QMouseEvent *event)
{

    if (event->button() == Qt::LeftButton) {
        dragPos = event->globalPos() - frameGeometry().topLeft(); // 记录鼠标按下时相对窗口左上角的偏移
        initialGeometry = this->geometry(); // 记录窗口初始几何信息
        resizeDir = getResizeDirction(event->pos()); //鼠标当前在窗口的哪个边缘（判断是否要缩放）
        //不用再往上传递
        event->accept();
    }
}

void FFCapWindow::mouseMoveEvent(QMouseEvent *event)
{
    // 需要过滤掉QComboBox，否则会瞬移 防止下拉框干扰窗口拖动，导致界面瞬移
    QWidget *clickedWidget = childAt(event->pos());
    if (clickedWidget && clickedWidget->isWidgetType() && qobject_cast<QComboBox*>(clickedWidget)) {
        return; // 点击在 QComboBox 上，不执行窗口操作
    }

    if (event->buttons() & Qt::LeftButton && resizeDir != NODIR) {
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
        default:
            break;
        }
        //记录缩放是否合法
        bool canResize = true;
        if ((resizeDir == TOP || resizeDir == BOTTOM) && newGeometry.height() < this->minimumHeight()) {
            newGeometry.setTop(initialGeometry.top() + initialGeometry.height() - this->minimumHeight());
            canResize = false;
        }
        else if ((resizeDir == LEFT || resizeDir == RIGHT) && newGeometry.width() < this->minimumWidth()) {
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
            if (newGeometry.width() < this->minimumWidth()) {
                newGeometry.setLeft(initialGeometry.right() - this->minimumWidth());
                canResize = false;
            }
            if (newGeometry.height() < this->minimumHeight()) {
                newGeometry.setBottom(initialGeometry.top() + this->minimumHeight());
                canResize = false;
            }
        }
        // 添加右下角缩放最小尺寸判断
        else if (resizeDir == BOTTOM_RIGHT) {
            if (newGeometry.width() < this->minimumWidth()) {
                newGeometry.setRight(initialGeometry.left() + this->minimumWidth());
                canResize = false;
            }
            if (newGeometry.height() < this->minimumHeight()) {
                newGeometry.setBottom(initialGeometry.top() + this->minimumHeight());
                canResize = false;
            }
        }

        if (canResize) {
            this->setGeometry(newGeometry);
        }
    }
    else {
        ResizeDir dir = getResizeDirction(event->pos());
        switch (dir) {
        case TOP:
        case BOTTOM:
            setCursor(Qt::SizeVerCursor);
            break;
        case LEFT:
        case RIGHT:
            setCursor(Qt::SizeHorCursor);
            break;
        case BOTTOM_LEFT:
            setCursor(Qt::SizeBDiagCursor);
            break;
        case BOTTOM_RIGHT:
            setCursor(Qt::SizeFDiagCursor);
            break;
        default:
            setCursor(Qt::ArrowCursor);
            break;
        }
        QWidget::mouseMoveEvent(event);
    }
}

void FFCapWindow::mouseReleaseEvent(QMouseEvent *event)
{
    //只处理左键松开
    if (event->button() == Qt::LeftButton) {
        resizeDir = NODIR;
        //把鼠标恢复成普通箭头
        setCursor(Qt::ArrowCursor);
    }
}
//窗口放大 / 缩小时，让所有视频画面（摄像头 / 屏幕 / 视频）跟着自适应，不变形、不跑偏！
void FFCapWindow::resizeEvent(QResizeEvent *event)
{

    for(auto pChildWidget : renderWidgetSet){
        //如果控件存在 + 允许移动
        if(pChildWidget != nullptr && pChildWidget->getMoveFlag()){
            //重新计算相对比例
            calcChildWidget(pChildWidget);
            //计算完关闭移动标记，防止错乱
            pChildWidget->setMoveFlag(false);
        }
        //根据新窗口大小，重新设置画面的位置和大小
        resizeChildWidget(pChildWidget);
    }
    QWidget::resizeEvent(event);
}

//右上角x键 鼠标左键点击
void FFCapWindow::on_closeBtn_clicked()
{
    this->close();
}
//窗口最大化
void FFCapWindow::on_maximizeBtn_clicked()
{
    // 遍历所有视频画面控件（摄像头、屏幕、视频）
    for(auto pChildWidget : renderWidgetSet){
        // 如果控件为空 或者 不允许移动，跳过不处理
        if(pChildWidget == nullptr || !pChildWidget->getMoveFlag()){
            continue;
        }
        // 【重新计算子控件相对父容器的比例】
        calcChildWidget(pChildWidget);
        // 【根据新窗口大小，重新设置子控件位置大小】
        resizeChildWidget(pChildWidget);
        // 重置移动标记，防止拖动异常
        pChildWidget->setMoveFlag(false);
    }

    // 索引0：最大化图标（点击后窗口变大） 索引1：还原图标（点击后窗口变小）
    static const QString maxmizeStyle[2] =
    {
        "QPushButton{background-image:url(:/image/maximize_1.svg);background-repeat:no-repeat;background-position:center; border:none;}"
        "QPushButton:hover{background-color:#2B2B2B;}",

        "QPushButton{background-image:url(:/image/maximize_0.svg);background-repeat:no-repeat;background-position:center; border:none;}"
        "QPushButton:hover{background-color:#2B2B2B;}",
    };
    static bool flag =false;
    if (flag) {
        // 当前是最大化 → 切换为 普通窗口
        this->showNormal();
        ui->maximizeBtn->setStyleSheet(maxmizeStyle[0]);
    }
    else {
        // 当前是普通窗口 → 切换为 最大化
        this->showMaximized();
        ui->maximizeBtn->setStyleSheet(maxmizeStyle[1]);
    }
    // 切换 flag：0变1，1变0
    flag ^=1 ;
    // 把窗口状态同步给成员变量
    maxSizeFlag = flag;

}
//最小化按键 鼠标左键点击
void FFCapWindow::on_minimizeBtn_clicked()
{
    //将当前窗口最小化，显示在系统任务栏
    showMinimized();
}

//根据鼠标当前坐标，判断鼠标落在窗口哪个边缘 / 角落，返回对应的缩放方向
enum ResizeDir FFCapWindow::getResizeDirction(const QPoint &pos)
{
    enum ResizeDir ret = NODIR;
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

    if(pos.x() < BORDER_WIDTH && pos.y() > height() - BORDER_WIDTH){
        ret = BOTTOM_LEFT;
    }

    else if(pos.x() > width() - BORDER_WIDTH && pos.y() > height() - BORDER_WIDTH){
        ret = BOTTOM_RIGHT;
    }
    return ret;
}

//让摄像头 / 屏幕 / 视频画面，跟着父窗口大小变化，自动等比例缩放并保持位置不变。
void FFCapWindow::resizeChildWidget(FFRenderWidget *pChildWidget)
{
    //获取视频显示父容器的Rect位置和大小
    QRect glRect = ui->GLRenderWidget->geometry();

    // 计算新的 X 坐标
    int newX = glRect.x() + glRect.width() * pChildWidget->xRatio;
    int newY = glRect.y() + glRect.height() * pChildWidget->yRatio;
    // 计算新宽度
    int newWidth = glRect.width() * pChildWidget->widthRatio;
    int newHeight = glRect.height() * pChildWidget->heightRatio;
    pChildWidget->setGeometry(newX, newY, newWidth, newHeight);
}

//把子控件（摄像头 / 屏幕 / 视频画面）的 位置、宽高 转换成 相对于父容器的 比例值，保存起来，方便后面窗口缩放时使用。
void FFCapWindow::calcChildWidget(FFRenderWidget *pChildWidget)
{
    //获取视频显示父容器的Rect位置和大小
    QRect glRect = ui->GLRenderWidget->geometry();

    //计算 X 方向比例 子控件在父容器内部的 X 偏移 / 父容器宽度 = X 比例
    pChildWidget->xRatio = (pChildWidget->x() - glRect.x()) / (qreal)glRect.width();
    pChildWidget->yRatio = (pChildWidget->y() - glRect.y()) / (qreal)glRect.height();
    //计算宽度比例 子控件宽度 ÷ 父容器宽度 = 宽度比例
    pChildWidget->widthRatio = pChildWidget->width() / (qreal)glRect.width();
    pChildWidget->heightRatio = pChildWidget->height() / (qreal)glRect.height();
}

//把对应窗口「置顶」，并调整另外两个窗口的堆叠层级顺序。
void FFCapWindow::adjustStatckNumber(int type)
{
    // 先把传入的类型存入最顶层
    overlayNumbers[0] = type;
    //根据置顶类型分情况处理
    switch (type) {
    //情况 1：让 视频（VIDEO）置顶
    case VIDEO:
        if (cameraWidget && screenWidget) {
            // 比较它们原来的层级，谁大谁在上
            if (cameraWidget->getStackNumber() > screenWidget->getStackNumber()) {
                setStackOrder(cameraWidget, screenWidget);  //2,3
            }
            else {
                setStackOrder(screenWidget, cameraWidget);
            }
        }
        else {
            setStackOrder(cameraWidget, screenWidget);
        }
        break;

    case CAMERA:
        if(videoWidget && screenWidget){
            if(videoWidget->getStackNumber() > screenWidget->getStackNumber()){
                setStackOrder(videoWidget, screenWidget);
            }
            else{
                setStackOrder(screenWidget, videoWidget);
            }

        }
        else{
            setStackOrder(videoWidget, screenWidget);
        }
        break;

    case SCREEN:
        if(videoWidget && cameraWidget){
            if(videoWidget->getStackNumber() > cameraWidget->getStackNumber()){
                setStackOrder(videoWidget, cameraWidget);
            }
            else{
                setStackOrder(cameraWidget, videoWidget);
            }
        }
        else{
            setStackOrder(videoWidget, cameraWidget);
        }
        break;
    }
}
//返回渲染控件层级数组
const std::vector<int>& FFCapWindow::getOverlayNumbers()
{
    return overlayNumbers;
}

void FFCapWindow::setCaptureProcessTime(int64_t seconds)
{
    //计算 小时
    int64_t hours = seconds / 3600;
    seconds %= 3600;

    //计算 分钟
    int64_t minutes = seconds / 60;
    seconds %= 60;

    //在ui界面的captureProcessTimeLabel标签上显示
    ui->captureProcessTimeLabel->setText(
                QString("%1:%2:%3")
                .arg(hours, 2, 10, QChar('0'))
                .arg(minutes, 2, 10, QChar('0'))
                .arg(seconds, 2, 10, QChar('0'))
                );
}

void FFCapWindow::setStackOrder(FFRenderWidget *widget1, FFRenderWidget *widget2)
{
    //widget2 在上 widget1 在下 同时把这两个画面的类型存入数组 overlayNumbers
    if (widget1 && widget2) {
        widget1->setStackNumber(3);
        widget2->setStackNumber(2);
        overlayNumbers[2] = widget1->getType();
        overlayNumbers[1] = widget2->getType();
    }
    else if (widget1) {
        widget1->setStackNumber(2);
        overlayNumbers[2] = widget1->getType();
        overlayNumbers[1] = -1;
    }
    else if (widget2) {
        widget2->setStackNumber(2);
        overlayNumbers[2] = widget2->getType();
        overlayNumbers[1] = -1;
    }
}
//点击开始 / 暂停按钮 → 切换状态 → 发送(推流/录屏)指令 / 暂停指令给后台线程 → 更新按钮显示
void FFCapWindow::on_startBtn_clicked()
{
    //切换暂停标记（取反：0 变 1，1 变 0）
    pauseFlag ^= 1;
    //如果当前是【暂停状态】，创建一个暂停事件并入队
    if(pauseFlag){
        FFEvent* pauseEvent = new FFPauseEvent(captureCtx);
        evQueue->enqueue(pauseEvent);
    }
    //否则 → 执行【开始（录屏/推流） / 恢复（推流/录屏）】
    else{
        std::string url,format;
        // 判断是【本地录制】还是【直播推流】
        //【本地录制】模式
        if(ui->captureRadioButton->isChecked()){
            //获取本地录制保存的文件名称
            url = ui->captureLineEdit->text().toStdString();
            format = "mp4";
        }
        //【直播推流】模式
        else{
            //获取直播流地址
            url = ui->liveLineEdit->text().toStdString();
            //判断地址的前4的字符
            if(url.substr(0,4) == "rtmp")
                format = "flv";
            else if(url.substr(0,4) == "rtsp"){
                //rtsp 既是协议名，这里也当作封装格式标识使用
                format = "rtsp";
            }
        }
        // 如果还没开始 → 发送【开始事件】
        if(!startFlag){
            FFEvent* startEvent = new FFStartEvent(captureCtx,url,format);
            evQueue->enqueue(startEvent);
        }
        // 已经开始 → 发送【恢复事件】
        else{
            FFEvent* pauseEvent = new FFPauseEvent(captureCtx);
            evQueue->enqueue(pauseEvent);
        }

    }
    //标记已启动，并更新按钮样式
    startFlag = true;
    setPauseUI(pauseFlag);
}

//摄像头开关勾选框的点击事件函数 勾选 → 打开摄像头并显示画面；取消勾选 → 关闭摄像头并销毁画面
void FFCapWindow::on_cameraCheckBox_toggled(bool checked)
{
    //如果摄像头下拉框当前是第 0 项.直接返回，不打开摄像头
    if(ui->cameraComboBox->currentIndex() == 0){
        return;
    }
    //如果用户【勾选摄像头】（checked = true）
    if(checked){
        // 如果摄像头控件还没创建，就创建
        if(!cameraWidget){
            cameraWidget = new FFRenderWidget(vFilter,CAMERA,ui->GLRenderWidget);
            // 显示画面
            cameraWidget->setVisible(true);
            // 摄像头渲染控件加入画面管理集合
            renderWidgetSet.insert(cameraWidget);
            // 让摄像头画面置顶显示
            adjustStatckNumber(CAMERA);

            FFEvent* openSourceEv = nullptr;
            //判断用户选的是【摄像头 1】
            if(ui->cameraComboBox->currentIndex() == 1){
                //创建打开资源事件，用到了多态
                openSourceEv = new FFOpenSourceEvent(captureCtx,CAMERA,FFCaptureURLS::CAMERA1_URL,"dshow");
            }
            //判断用户选的是【摄像头 2】
            else if(ui->cameraComboBox->currentIndex() == 2){
                openSourceEv = new FFOpenSourceEvent(captureCtx,CAMERA,FFCaptureURLS::CAMERA2_URL,"dshow");
            }
            evQueue->enqueue(openSourceEv);
        }
    }
    //用户【取消勾选】摄像头了（checked = false）
    else{
        //如果摄像头画面控件已经创建（不为空）
        if(cameraWidget){
            //在画面管理集合里找到 cameraWidget
            auto iter = renderWidgetSet.find(cameraWidget);
            if(iter != renderWidgetSet.end()){
                //如果找到了cameraWidget，从控件管理里删掉摄像头控件
                renderWidgetSet.erase(iter);
            }
            //清空画面位置（x,y,w,h 都设为 0） 销毁摄像头画面，释放内存 指针指向空
            cameraWidget->setFilterPos(0,0,0,0);
            delete cameraWidget;
            cameraWidget = nullptr;

            //创建一个关闭资源事件
            FFEvent* closeSourceEv = new FFCloseSourceEvent(captureCtx,CAMERA);
            evQueue->enqueue(closeSourceEv);
            // 禁用200ms，防重复点击
            changeUIState(ui->cameraCheckBox);
            changeUIState(ui->cameraComboBox);
        }
    }
}

//摄像头下拉选择框切换选项时触发的函数。
void FFCapWindow::on_cameraComboBox_currentIndexChanged(int index)
{
    // 摄像头开关没有勾选
    if(!ui->cameraCheckBox->isChecked()){
        return;
    }
    //如果摄像头下拉框当前是第 0 项. 不打开摄像头
    //如果由第 1 项 / 第 2 项 切换到 第 0 项 关闭摄像头
    if(index == 0){
        if(cameraWidget){
            auto iter = renderWidgetSet.find(cameraWidget);
            if(iter != renderWidgetSet.end()){
                renderWidgetSet.erase(iter);
            }
            cameraWidget->setFilterPos(0,0,0,0);
            delete cameraWidget;
            cameraWidget = nullptr;

            // 发送事件给FFmpeg，关闭摄像头设备
            FFEvent* closeSourceEv = new FFCloseSourceEvent(captureCtx,CAMERA);
            evQueue->enqueue(closeSourceEv);
            changeUIState(ui->cameraComboBox);
            changeUIState(ui->cameraCheckBox);
        }
    }
    else{
        //如果画面还没创建（第一次选）
        if(!cameraWidget){
            cameraWidget = new FFRenderWidget(vFilter,CAMERA,ui->GLRenderWidget);
            //             cameraWidget->setFilterPos(0,0,cameraWidget->width(),cameraWidget->height());
            cameraWidget->setVisible(true);
            renderWidgetSet.insert(cameraWidget);
            adjustStatckNumber(CAMERA); // 置顶显示

            FFEvent* openSourceEv = nullptr;
            if(ui->cameraComboBox->currentIndex() == 1){
                openSourceEv = new FFOpenSourceEvent(captureCtx,CAMERA,FFCaptureURLS::CAMERA1_URL,"dshow");
            }
            else if(ui->cameraComboBox->currentIndex() == 2){
                openSourceEv = new FFOpenSourceEvent(captureCtx,CAMERA,FFCaptureURLS::CAMERA2_URL,"dshow");
            }
            evQueue->enqueue(openSourceEv);

            changeUIState(ui->cameraComboBox);
            changeUIState(ui->cameraCheckBox);
        }
        //已经有画面（正在切换摄像头，比如 1→2）
        else{
            //删除旧画面 + 关闭旧摄像头
            auto iter = renderWidgetSet.find(cameraWidget);
            if(iter != renderWidgetSet.end()){
                renderWidgetSet.erase(iter); // 从画面管理列表删掉
            }
            //清空旧画面位置
            cameraWidget->setFilterPos(0,0,0,0);

            //先保存旧摄像头位置信息，销毁旧摄像头画面，释放内存
            auto cameraPos = cameraWidget->pos();
            delete cameraWidget;
            cameraWidget = nullptr;

            //创建关闭资源事件，关闭旧摄像头
            FFEvent* closeSourceEv = new FFCloseSourceEvent(captureCtx,CAMERA);
            evQueue->enqueue(closeSourceEv);

            //防止竞争
            //            QThread::msleep(50);

            //创建新的摄像头画面
            cameraWidget = new FFRenderWidget(vFilter,CAMERA,ui->GLRenderWidget);
            //把新画面移到刚才保存的旧位置
            cameraWidget->move(cameraPos);
            //显示画面，加入管理列表，置顶
            cameraWidget->setVisible(true);
            renderWidgetSet.insert(cameraWidget);
            adjustStatckNumber(CAMERA);

            FFEvent* openSourceEv = nullptr;
            if(ui->cameraComboBox->currentIndex() == 1){
                openSourceEv = new FFOpenSourceEvent(captureCtx,CAMERA,FFCaptureURLS::CAMERA1_URL,"dshow");
            }
            else if(ui->cameraComboBox->currentIndex() == 2){
                openSourceEv = new FFOpenSourceEvent(captureCtx,CAMERA,FFCaptureURLS::CAMERA2_URL,"dshow");
            }
            evQueue->enqueue(openSourceEv);

            changeUIState(ui->cameraComboBox);
            changeUIState(ui->cameraCheckBox);
        }
    }
}

//屏幕采集勾选框的开关逻辑
void FFCapWindow::on_screenCheckBox_toggled(bool checked)
{
    //勾选屏幕采集（checked = true）
    if(checked){
        if(screenWidget == nullptr){
            // 创建屏幕画面渲染控件
            screenWidget = new FFRenderWidget(vFilter,SCREEN,ui->GLRenderWidget);
            screenWidget->setVisible(true);
            renderWidgetSet.insert(screenWidget);
            adjustStatckNumber(SCREEN);

            FFEvent* openSourceEv = new FFOpenSourceEvent(captureCtx,SCREEN,FFCaptureURLS::SCREEN_URL,"dshow");
            evQueue->enqueue(openSourceEv);
            changeUIState(ui->screenCheckBox);
        }
    }
    //取消勾选屏幕采集
    else{
        if(screenWidget){
            auto iter = renderWidgetSet.find(screenWidget);
            if(iter != renderWidgetSet.end()){
                renderWidgetSet.erase(iter);
            }
            screenWidget->setFilterPos(0,0,0,0);
            delete screenWidget;
            screenWidget = nullptr;

            FFEvent* closeSourceEv = new FFCloseSourceEvent(captureCtx,SCREEN);
            evQueue->enqueue(closeSourceEv);
            changeUIState(ui->screenCheckBox);
        }
    }
}
//本地视频文件勾选框的开关函数
void FFCapWindow::on_videoCheckBox_toggled(bool checked)
{
    if(checked){
        QString filePath = QFileDialog::getOpenFileName(this,"选择视频文件",QDir::homePath(), "视频文件 (*.mp4 *.flv *.ts)");
        if (filePath.isEmpty()) {
            ui->videoCheckBox->setChecked(false);
        }
        else{
            if(videoWidget == nullptr){
                videoWidget = new FFRenderWidget(vFilter,VIDEO,ui->GLRenderWidget);
                videoWidget->setVisible(true);
                renderWidgetSet.insert(videoWidget);
                adjustStatckNumber(VIDEO);

                std::string format =  filePath.section('.',-1).toStdString();
                FFEvent* openSourceEv = new FFOpenSourceEvent(captureCtx,VIDEO,filePath.toStdString(),format);
                evQueue->enqueue(openSourceEv);
                changeUIState(ui->videoCheckBox);
            }
        }
    }
    else{
        if(videoWidget){
            auto iter = renderWidgetSet.find(videoWidget);
            if(iter != renderWidgetSet.end()){
                renderWidgetSet.erase(iter);
            }
            videoWidget->setFilterPos(0,0,0,0);
            delete videoWidget;
            videoWidget = nullptr;

            FFEvent* closeSourceEv = new FFCloseSourceEvent(captureCtx,VIDEO);
            evQueue->enqueue(closeSourceEv);
            changeUIState(ui->videoCheckBox);
        }
    }
}

//麦克风开关勾选框 勾选 = 打开麦克风录音；取消勾选 = 关闭麦克风
void FFCapWindow::on_microphoneCheckBox_toggled(bool checked)
{
    if(checked){
        FFEvent* openSourceEv = new FFOpenSourceEvent(captureCtx,MICROPHONE,FFCaptureURLS::MICROPHONE_URL,"dshow");
        evQueue->enqueue(openSourceEv);
    }
    else{
        FFEvent* closeSourceEv = new FFCloseSourceEvent(captureCtx,MICROPHONE);
        evQueue->enqueue(closeSourceEv);
        changeUIState(ui->microphoneCheckBox);
    }
}
//桌面音频开关勾选框
void FFCapWindow::on_audioCheckBox_toggled(bool checked)
{
    if(checked){
        FFEvent* openSourceEv = new FFOpenSourceEvent(captureCtx,AUDIO,FFCaptureURLS::AUDIO_URL,"dshow");
        evQueue->enqueue(openSourceEv);
    }
    else{
        FFEvent* closeSourceEv = new FFCloseSourceEvent(captureCtx,AUDIO);
        evQueue->enqueue(closeSourceEv);
        changeUIState(ui->audioCheckBox);
    }
}

//【停止按钮】 的鼠标左键单击事件
void FFCapWindow::on_stopBtn_clicked()
{
    // 如果还没开始（采集启动标记为false），直接返回，不做任何操作
    if(!startFlag){
        return;
    }

    // 标记为暂停状态
    pauseFlag = true;
    // 标记为【已停止】
    startFlag = false;
    //界面按钮样式0 切换为 界面按钮样式1
    setPauseUI(pauseFlag);
    ui->captureProcessTimeLabel->setText("00:00:00");

    //创建一个停止事件并入队，用到了多态
    FFEvent* stopEvent = new FFStopEvent(captureCtx);
    evQueue->enqueue(stopEvent);


}

//界面上的美颜勾选框 勾选美颜 → 开启磨皮 + 美白；取消勾选 → 关闭美颜，恢复原始画面
void FFCapWindow::on_beautyCheckBox_toggled(bool checked)
{
    //创建一个美颜事件指针
    FFEvent* beautyEvent = nullptr;
    //勾选上美颜勾选框(checked为true)
    if(checked){
        // 获取滑块当前的数值（磨皮强度、美白强度）
        int smoothValue = ui->smoothSlider->value();
        int whiteValue = ui->whiteSlider->value();

        // 创建美颜事件，把磨皮、美白值传进去
        beautyEvent = new FFBeautyEvent(captureCtx,smoothValue,whiteValue);
        evQueue->enqueue(beautyEvent);
    }
    else{
        // 创建关闭美颜事件：磨皮=0，美白=0（无效果）
        beautyEvent = new FFBeautyEvent(captureCtx,0,0);
        evQueue->enqueue(beautyEvent);
    }
}

//麦克风音量调节滑块值  拖动麦克风音量滑块 → 实时调整麦克风录音音量
void FFCapWindow::on_microphoneVlomeSlider_valueChanged(int value)
{
    //把滑块的 0~100 整数 转成 FFmpeg 能用的 0.0 ~ 1.0 小数
    double volume = value * 1.0 / 100;

    //创建一个音量调节事件
    FFEvent* volumeEvent = new FFVolumeEvent(captureCtx,volume,MICROPHONE);
    evQueue->enqueue(volumeEvent);
}

//拖动磨皮滑块 → 实时调整摄像头画面的磨皮程度（磨皮变强 / 变弱）
void FFCapWindow::on_smoothSlider_valueChanged(int value)
{
    if(!ui->beautyCheckBox->isChecked()){
        return;
    }
    int whiteValue = ui->whiteSlider->value();

    //创建美颜事件
    FFEvent* beautyEvent  = beautyEvent = new FFBeautyEvent(captureCtx,value,whiteValue);
    evQueue->enqueue(beautyEvent);
}

void FFCapWindow::on_whiteSlider_valueChanged(int value)
{
    if(!ui->beautyCheckBox->isChecked()){
        //美颜开关没有勾选，直接返回
        return;
    }
    //获取美白滑块当前的值
    int smoothValue = ui->smoothSlider->value();

    //创建磨皮事件
    FFEvent* beautyEvent  = beautyEvent = new FFBeautyEvent(captureCtx,smoothValue,value);
    evQueue->enqueue(beautyEvent);
}

//拖动滑块 → 实时调整电脑声音的音量大小
void FFCapWindow::on_audioVolumeSlider_valueChanged(int value)
{
    double volume = value * 1.0 / 100;

    FFEvent* volumeEvent = new FFVolumeEvent(captureCtx,volume,AUDIO);
    evQueue->enqueue(volumeEvent);
}
