#include "ffglrenderwidget.h"
#include<QMouseEvent>

// 顶点数据（位置(x,y) + 纹理坐标(u,v)）
const QVector<float> FFGLRenderWidget::vertices = {
    -1.0f,  1.0f,  0.0f, 0.0f,  // 顶点0：左上
    -1.0f, -1.0f,  0.0f, 1.0f,  // 顶点1：左下
    1.0f, -1.0f,  1.0f, 1.0f,  // 顶点2：右下
    1.0f,  1.0f,  1.0f, 0.0f   // 顶点3：右上
};

const QVector<unsigned int> FFGLRenderWidget::indices = {0, 1, 2, 3};

FFGLRenderWidget::FFGLRenderWidget(QWidget *parent) : QOpenGLWidget(parent) {
    setMinimumSize(100,100);
    // 确保每个实例使用独立的着色器程序
    shaderProgram = new QOpenGLShaderProgram(this);
}

FFGLRenderWidget::~FFGLRenderWidget() {
    makeCurrent();
    glDeleteVertexArrays(1, &vao);
    glDeleteBuffers(1, &vboVertice);
    glDeleteBuffers(1, &ebo);
    glDeleteTextures(1, &yTexture);
    glDeleteTextures(1, &uTexture);
    glDeleteTextures(1, &vTexture);

    // 清理着色器程序
    delete shaderProgram;

    doneCurrent();
}

void FFGLRenderWidget::setAspect(float aspect_)
{
    aspect = aspect_;
}

/**
 * @brief 设置控件为黑屏状态
 * @details 初始化YUV纹理为黑色（Y=0, U=128, V=128）
 */
void FFGLRenderWidget::setBlackScreen()
{
    makeCurrent();

    // 配置纹理参数并初始化为黑色YUV数据
    uint8_t yData = 0;    // Y分量全0
    uint8_t uData = 128;  // U分量全128
    uint8_t vData = 128;  // V分量全128

    // 初始化Y纹理
    glBindTexture(GL_TEXTURE_2D, yTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, 1, 1, 0, GL_RED, GL_UNSIGNED_BYTE, &yData);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    // 初始化U纹理
    glBindTexture(GL_TEXTURE_2D, uTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, 1, 1, 0, GL_RED, GL_UNSIGNED_BYTE, &uData);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    // 初始化V纹理
    glBindTexture(GL_TEXTURE_2D, vTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, 1, 1, 0, GL_RED, GL_UNSIGNED_BYTE, &vData);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    update();
    doneCurrent();
}

/**
  * @brief 设置是否保持视频原始比例
  * @param flag true-保持比例（添加黑边），false-拉伸填充控件
  */
void FFGLRenderWidget::setKeepRatio(bool flag)
{
    keepRatio = flag;
}

//给视频渲染做一次性准备工作：初始化 OpenGL 环境、创建顶点缓冲、创建 YUV 纹理、初始化成黑屏、加载着色器。
void FFGLRenderWidget::initializeGL() {
    // 初始化 OpenGL 函数 + 设置清屏颜色
    initializeOpenGLFunctions();
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);

    // 初始化缓冲对象
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vboVertice);
    glGenBuffers(1, &ebo);

    // 配置顶点数据
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vboVertice);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

    // 设置顶点属性指针
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
    glEnableVertexAttribArray(1);

    // 解绑VAO
    glBindVertexArray(0);

    // 初始化纹理 YUV 三个纹理
    glGenTextures(1, &yTexture);
    glGenTextures(1, &uTexture);
    glGenTextures(1, &vTexture);

    //初始绑定为黑屏
    // 配置纹理参数并初始化为黑色YUV数据
    uint8_t yData = 0;    // Y分量全0
    uint8_t uData = 128;  // U分量全128
    uint8_t vData = 128;  // V分量全128

    // 初始化Y纹理
    glBindTexture(GL_TEXTURE_2D, yTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, 1, 1, 0, GL_RED, GL_UNSIGNED_BYTE, &yData);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    // 初始化U纹理
    glBindTexture(GL_TEXTURE_2D, uTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, 1, 1, 0, GL_RED, GL_UNSIGNED_BYTE, &uData);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    // 初始化V纹理
    glBindTexture(GL_TEXTURE_2D, vTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, 1, 1, 0, GL_RED, GL_UNSIGNED_BYTE, &vData);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    // 加载着色器 1. 加载顶点着色器 2. 加载片段着色器（这里面才是 YUV 转 RGB） 3. 链接着色器程序
    if (!shaderProgram->addShaderFromSourceFile(QOpenGLShader::Vertex, ":/shaderSource/source.vert") ||
            !shaderProgram->addShaderFromSourceFile(QOpenGLShader::Fragment, ":/shaderSource/source.frag") ||
            !shaderProgram->link()) {
        qCritical() << "Shader error:" << shaderProgram->log();
    }
}

/**
 * @brief 渲染帧（重写QOpenGLWidget虚函数）
 * @details 清空缓冲区、绑定着色器和纹理、绘制四边形完成视频渲染
 */
void FFGLRenderWidget::paintGL() {
    //清空上一帧画面
    glClear(GL_COLOR_BUFFER_BIT);

    // 确保使用当前实例的着色器程序
    shaderProgram->bind();

    // 设置视口
    if(keepRatio){
        glViewport(viewportX, viewportY, viewportWidth, viewportHeight);
    }
    // 绑定纹理
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, yTexture);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, uTexture);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, vTexture);

    shaderProgram->setUniformValue("yTexture", 0);
    shaderProgram->setUniformValue("uTexture", 1);
    shaderProgram->setUniformValue("vTexture", 2);

    // 绘制四边形
    glBindVertexArray(vao);
    glDrawElements(GL_TRIANGLE_FAN, 4, GL_UNSIGNED_INT, nullptr);
    //解绑、清理、结束
    glBindVertexArray(0);

    shaderProgram->release();
}

//保持视频画面原始比例，窗口拉伸时自动加黑边，不让视频被压扁 / 拉长。当你拖动窗口大小时，Qt 会自动调用这个函数。
void FFGLRenderWidget::resizeGL(int w, int h) {
    if(keepRatio){
        const float targetAspect = aspect;
        const float currentAspect = static_cast<float>(w) / h; // 窗口当前的宽高比

        if (currentAspect > targetAspect) {
            // 窗口过宽，左右加黑边
            viewportWidth = static_cast<int>(h * targetAspect);
            viewportHeight = h;
            viewportX = (w - viewportWidth) / 2;
            viewportY = 0;
        } else {
            // 窗口过高，上下加黑边
            viewportWidth = w;
            viewportHeight = static_cast<int>(w / targetAspect);
            viewportX = 0;
            viewportY = (h - viewportHeight) / 2;
        }
    }
}

//监听鼠标左键双击 → 发出一个双击信号 → 交给上层处理
void FFGLRenderWidget::mouseDoubleClickEvent(QMouseEvent *event)
{
    //在这个视频控件上双击鼠标，会发出mouseDoubleClick()信号
    if(event->button() == Qt::LeftButton){
        emit mouseDoubleClick();
    }

    //最后调用父类的双击事件
    QOpenGLWidget::mouseDoubleClickEvent(event);
}

//捕获鼠标单击 → 发出上面的 mouseClick() 信号
void FFGLRenderWidget::mousePressEvent(QMouseEvent *event)
{
    if(event->button() == Qt::LeftButton){
        emit mouseClick();
    }

    QOpenGLWidget::mousePressEvent(event);
}

//接收一帧 YUV 视频数据 → 上传给显卡的 OpenGL 纹理 → 触发画面更新
void FFGLRenderWidget::setYUVData(uint8_t *yData, uint8_t *uData, uint8_t *vData, int width, int height) {
    //绑定 OpenGL 上下文
    makeCurrent();

    // 上传Y分量
    glBindTexture(GL_TEXTURE_2D, yTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, width, height, 0, GL_RED, GL_UNSIGNED_BYTE, yData);

    // 上传UV分量（宽高各减半）
    int uvWidth = width / 2;
    int uvHeight = height / 2;
    glBindTexture(GL_TEXTURE_2D, uTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, uvWidth, uvHeight, 0, GL_RED, GL_UNSIGNED_BYTE, uData);
    glBindTexture(GL_TEXTURE_2D, vTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, uvWidth, uvHeight, 0, GL_RED, GL_UNSIGNED_BYTE, vData);

    update();
    doneCurrent();

    delete[] yData;
    delete[] uData;
    delete[] vData;
}

// 直接接收 FFmpeg 解码后的视频帧 → 上传到显卡 → 显示画面
void FFGLRenderWidget::setYUVData(AVFrame *frame)
{
    makeCurrent();

    int width = frame->width;
    int height = frame->height;

    // 上传Y分量
    glBindTexture(GL_TEXTURE_2D, yTexture);
    // 设置行对齐，处理FFmpeg数据格式
    glPixelStorei(GL_UNPACK_ROW_LENGTH, frame->linesize[0] / sizeof(uint8_t));
    // 真正把Y数据传给显卡
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, width, height, 0, GL_RED, GL_UNSIGNED_BYTE, frame->data[0]);
    // 恢复默认行对齐
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);

    // 上传UV分量（宽高各减半）
    int uvWidth = width / 2;
    int uvHeight = height / 2;

    // 上传U分量
    glBindTexture(GL_TEXTURE_2D, uTexture);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, frame->linesize[1] / sizeof(uint8_t));
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, uvWidth, uvHeight, 0, GL_RED, GL_UNSIGNED_BYTE, frame->data[1]);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);

    // 上传V分量
    glBindTexture(GL_TEXTURE_2D, vTexture);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, frame->linesize[2] / sizeof(uint8_t));
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, uvWidth, uvHeight, 0, GL_RED, GL_UNSIGNED_BYTE, frame->data[2]);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);

    update();
    doneCurrent();

    av_frame_unref(frame);
    av_frame_free(&frame);
}
