#ifndef FFGLRENDERWIDGET_H
#define FFGLRENDERWIDGET_H

#include <QOpenGLWidget>
#include <QOpenGLShaderProgram>
#include <QVector>
#include <QOpenGLTexture>
#include <QOpenGLFunctions_4_5_Core>
#include<iostream>

extern "C"{
#include<libavformat/avformat.h>
}

class FFGLRenderWidget : public QOpenGLWidget, protected QOpenGLFunctions_4_5_Core
{
    Q_OBJECT

signals:
    //自定义信号，当控件被鼠标左键双击时触发该信号
    void mouseDoubleClick();
    //当控件被鼠标左键单击时触发该信号
    void mouseClick();
public:
    explicit FFGLRenderWidget(QWidget *parent = nullptr);
    ~FFGLRenderWidget() override;
    void setAspect(float aspect_);
    void setBlackScreen();
    void setKeepRatio(bool flag);
public slots:
    void setYUVData(uint8_t *yData, uint8_t *uData, uint8_t *vData, int width, int height);
    void setYUVData(AVFrame* frame);
protected:
    void initializeGL() override;
    void paintGL() override;
    void resizeGL(int w, int h) override;
    void mouseDoubleClickEvent(QMouseEvent*event)override;
    void mousePressEvent(QMouseEvent*event)override;
    void initShaders();
private:
    // 静态顶点数据：位置(x,y) + 纹理坐标(u,v)（全屏四边形）
    static const QVector<float> vertices;
    // 索引数据：绘制四边形的索引（三角扇方式）
    static const QVector<unsigned int> indices;

    // OpenGL缓冲对象ID
    GLuint vao = 0;          // 顶点数组对象
    GLuint vboVertice = 0;   // 顶点缓冲对象
    GLuint ebo = 0;          // 索引缓冲对象

    // YUV纹理ID
    GLuint yTexture;         // Y分量纹理
    GLuint uTexture;         // U分量纹理
    GLuint vTexture;         // V分量纹理

    // OpenGL着色器程序
    QOpenGLShaderProgram* shaderProgram = nullptr;

    // 视口相关参数
    float aspect = 16.0f /9;    // 默认视频宽高比（16:9）
    int viewportX = 0;          // 视口X偏移（保持比例时的黑边偏移）
    int viewportY = 0;          // 视口Y偏移（保持比例时的黑边偏移）
    int viewportWidth = 0;      // 视口宽度
    int viewportHeight = 0;     // 视口高度

    bool keepRatio = false;     // 是否保持视频原始比例标志
};

#endif // FFGLRENDERWIDGET_H
