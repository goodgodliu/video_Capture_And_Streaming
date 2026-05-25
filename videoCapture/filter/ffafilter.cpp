#include "ffafilter.h"
#include "queue/ffaframequeue.h"
#include "decoder/ffadecoder.h"
#include"clock/ffglobalclock.h"
#include"capture/ffcapturecontext.h"

using namespace  FFCaptureContextType;

#define FF_AUDIO_TIME_BASE {1 , 48000 }

FFAFilter::FFAFilter()
{

}

FFAFilter::~FFAFilter()
{
    if (filterGraph) {
        avfilter_graph_free(&filterGraph);
    }
    if(singleFilterGraph[0]){
        avfilter_graph_free(&singleFilterGraph[0]);
    }
    if(singleFilterGraph[1]){
        avfilter_graph_free(&singleFilterGraph[1]);
    }
}


void FFAFilter::init(FFAFrameQueue *encoderFrmQueue_, FFADecoder *aDecoder1_, FFADecoder *aDecoder2_)
{
    encoderFrmQueue = encoderFrmQueue_;

    aDecoder1 = aDecoder1_;
    aDecoder2 = aDecoder2_;
}

AVRational FFAFilter::getTimeBase()
{
    return FF_AUDIO_TIME_BASE;
}

AVMediaType FFAFilter::getMediaType()
{
    return AVMEDIA_TYPE_AUDIO;
}

// 动态调整系统声音的音量，并且实时生效！
void FFAFilter::setAudioVolume(double value) {
    std::lock_guard<std::mutex> lock(mutex);
    // 保存新音量
    audioVolume = value;

    if(singleFilterGraph[0]){
        std::cout << "adjust audio volume:" << audioVolume << std::endl;
        // 销毁旧的音量滤镜流水线
        destroyFilterGraph(singleFilterGraph[0]);
        // 用【新音量】重建流水线
        initSingleFilter(aDecoder1->getCodecCtx(),aDecoder1->getStream(),AUDIO);
    }
}

void FFAFilter::destroyFilterGraph(AVFilterGraph* filterGraph) {
    if (filterGraph) {
        avfilter_graph_free(&filterGraph);
        filterGraph = nullptr;
    }
}

void FFAFilter::setMicrophoneVolume(double value)
{
    std::lock_guard<std::mutex>lock(mutex);
    microphoneVolume = value;
    if (singleVolumeCtx[1]) {
        std::cout << "adjust microphone volume:" << microphoneVolume << std::endl;
        destroyFilterGraph(singleFilterGraph[1]);
        initSingleFilter(aDecoder2->getCodecCtx(),aDecoder2->getStream(),MICROPHONE);
    }
}

// 同时设置 系统音频音量 和 麦克风音量
void FFAFilter::setVolume(double value1, double value2)
{
    std::lock_guard<std::mutex>lock(mutex);
    if(value1 != -1){
        audioVolume = value1;
    }
    if(value2 !=-1){
        microphoneVolume = value2;
    }
    if(filterGraph){
        std::cout << "adjust audio volume:" << audioVolume << std::endl;
        std::cout << "adjust microphone volume:" << microphoneVolume << std::endl;

        //销毁旧滤镜图
        destroyFilterGraph(filterGraph);
        //用新音量重新创建整条流水线
        initFilter(aDecoder1->getCodecCtx(),aDecoder2->getCodecCtx(),aDecoder1->getStream(),aDecoder2->getStream());
    }
}

//负责把两路音频帧送入滤镜流水线 → 混音 + 调音量 → 取出处理好的音频 → 修正时间戳 → 送入编码队列。
int FFAFilter::sendFilter(AVFrame *frame1, AVFrame *frame2,int64_t start,int64_t pauseTime)
{
    std::lock_guard<std::mutex>lock(mutex);
    if(!frame1 || !frame2){
        if(frame1){
            av_frame_unref(frame1);
            av_frame_free(&frame1);
        }
        if(frame2){
            av_frame_unref(frame2);
            av_frame_free(&frame2);
        }
        return 0;
    }

    //如果滤镜还没创建 → 现在创建（懒加载）
    if (!bufferCtx1 || !bufferCtx2) {
        initFilter(aDecoder1->getCodecCtx(), aDecoder2->getCodecCtx(),
                   aDecoder1->getStream(), aDecoder2->getStream());
    }

    // 发送音频帧到滤镜图，把两路音频送入滤镜流水线（真正开始处理）
    int ret = av_buffersrc_add_frame_flags(bufferCtx1, frame1, AV_BUFFERSRC_FLAG_KEEP_REF);
    if (ret < 0) {
        std::cerr << "Failed to send frame to buffer1" << std::endl;
        printError(ret);
        return -1;
    }

    ret = av_buffersrc_add_frame_flags(bufferCtx2, frame2, AV_BUFFERSRC_FLAG_KEEP_REF);
    if (ret < 0) {
        std::cerr << "Failed to send frame to buffer2" << std::endl;
        printError(ret);
        return -1;
    }

    // 循环读取所有处理后的帧
    while (true) {
        AVFrame* filterFrame = av_frame_alloc();
        ret = av_buffersink_get_frame(bufferSinkCtx, filterFrame);

        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
            av_frame_free(&filterFrame);
            break;
        }
        if (ret < 0) {
            //av_buffersink_get_frame出现错误
            std::cerr << "Failed to get frame from sink" << std::endl;
            printError(ret);
            av_frame_free(&filterFrame);
            return -1;
        }

        //把混音后的音频送入编码队列
        encoderFrmQueue->enqueue(filterFrame);

        //调整时间戳
        auto end = av_gettime_relative();
        int64_t duration = 10 * (end - start);
        filterFrame->pts = av_gettime_relative() * 10 + duration - pauseTime * 10;

        av_frame_unref(filterFrame);
        av_frame_free(&filterFrame);
    }


    av_frame_unref(frame1);
    av_frame_free(&frame1);

    av_frame_unref(frame2);
    av_frame_free(&frame2);

    return 0;
}

//不做任何混音 / 音量处理，直接把音频帧打上正确时间戳 → 送入编码队列 → 释放帧内存。
void FFAFilter::sendFrame(AVFrame *frame,int64_t start,int64_t pauseTime)
{
    if(frame == nullptr){
        return;
    }
    // 获取当前系统时间（单位：0.1微秒，非常精确）
    auto end = av_gettime_relative() * 10;
    // 计算从录制开始到现在过了多久
    auto duration = (end - start);
    //给这一帧设置正确的播放时间戳
    frame->pts = av_gettime_relative() * 10 - duration - pauseTime * 10;
    encoderFrmQueue->enqueue(frame);
    av_frame_free(&frame);
}

//创建并搭建一条完整的 FFmpeg 音频混音流水线（两路音频 → 分别调音量 → 混音 → 输出）。
void FFAFilter::initFilter(AVCodecContext *codecCtx1_, AVCodecContext *codecCtx2_,
                           AVStream *stream1_, AVStream *stream2_)
{
    //保存传入的音频参数
    codecCtx1 = codecCtx1_;
    codecCtx2 = codecCtx2_;
    stream1 = stream1_;
    stream2 = stream2_;

    //创建滤镜总容器
    filterGraph = avfilter_graph_alloc();
    if (!filterGraph) {
        throw std::runtime_error("Failed to allocate filter graph");
    }

    // 创建输入缓冲区滤镜
    createBufferFilter(filterGraph,&bufferCtx1, codecCtx1, stream1, "in1");
    createBufferFilter(filterGraph,&bufferCtx2, codecCtx2, stream2, "in2");

    //创建音量滤镜
    createVolumeFilter(filterGraph, &volumeCtx1,audioVolume,"volume1");
    createVolumeFilter(filterGraph, &volumeCtx2,microphoneVolume,"volume2");

    // 创建混音滤镜，多路音频混合成一路
    createAmixFilter(filterGraph);

    // 创建降噪滤镜
    //    createAfftdnFilter(filterGraph);

    // 创建输出sink滤镜
    createBufferSinkFilter(filterGraph,&bufferSinkCtx,"out");

    // 构建滤镜链amix 输入 2 个 → 用 0 和 1. amix 输出 1 个 → 只用 0
    linkFilters(bufferCtx1, 0, volumeCtx1, 0);    // 输入1 -> 音量
    linkFilters(volumeCtx1,0,amixCtx,0);          //音量 -> 混音

    linkFilters(bufferCtx2, 0, volumeCtx2, 0);    // 输入2 -> 音量
    linkFilters(volumeCtx2, 0, amixCtx, 1);    // 音量 -> 混音

    //    linkFilters(amixCtx, 0, afftdnCtx, 0);     // 混音 -> 降噪
    linkFilters(amixCtx, 0, bufferSinkCtx, 0); // 降噪 -> 输出

    // 配置滤镜图
    avfilter_graph_set_auto_convert(filterGraph, AVFILTER_AUTO_CONVERT_ALL);
    //avfilter_graph_config是滤镜链的「启动开关」
    int ret = avfilter_graph_config(filterGraph, nullptr);
    if (ret < 0) {
        printError(ret);
        throw std::runtime_error("Filter graph config failed");
    }
}

// 辅助函数：创建输入缓冲区滤镜
void FFAFilter::createBufferFilter(AVFilterGraph* filterGraph,AVFilterContext** ctx,
                                   AVCodecContext* codecCtx,
                                   AVStream* stream,
                                   const char* name)
{
    //获取音频输入滤镜
    const AVFilter* bufferFilter = avfilter_get_by_name("abuffer");
    if (!bufferFilter) {
        throw std::runtime_error("abuffer filter not found");
    }

    AVRational timeBase1 = stream->time_base;
    //通道布局处理（重点）
    AVChannelLayout layout = {};
    uint64_t channel_mask = 0;

    // 用解码器的通道数，创建默认通道布局
    av_channel_layout_default(&layout,codecCtx->ch_layout.nb_channels);
    // 如果是原生布局，获取 mask 音频有几个声道、分别是什么位置。
    if (layout.order == AV_CHANNEL_ORDER_NATIVE) {
        channel_mask = layout.u.mask;
    }

    //拼接滤镜参数,将abuffer 必须的 4 个参数拼写在一起
    std::ostringstream args; //输出字符串流
    args << "time_base=" << timeBase1.num << "/" << timeBase1.den
         << ":sample_rate=" << FF_SAMPLE_RATE
         << ":sample_fmt=" << av_get_sample_fmt_name(FF_SAMPLE_FMT)
         << ":channel_layout=0x" << std::hex << channel_mask;

    // 创建滤镜实例
    int ret = avfilter_graph_create_filter(ctx, bufferFilter, name, args.str().c_str(),
                                           nullptr, filterGraph);
    if (ret < 0) {
        printError(ret);
        throw std::runtime_error("Failed to create abuffer filter");
    }
}

// 创建混音滤镜
void FFAFilter::createAmixFilter(AVFilterGraph* filterGraph)
{
    const AVFilter* amixFilter = avfilter_get_by_name("amix");
    amixCtx = createFilter(filterGraph,amixFilter, "amix", "inputs=2:duration=longest");
}

// 创建降噪滤镜， 获取 afftdn 滤镜
void FFAFilter::createAfftdnFilter(AVFilterGraph* filterGraph)
{
    const AVFilter* afftdnFilter = avfilter_get_by_name("afftdn");
    afftdnCtx = createFilter(filterGraph,afftdnFilter, "afftdn", "nf=-60:track_noise=1");
}

// 创建输出sink滤镜，所有混音、处理完的音频，必须从这个口取出来，才能送去编码。
void FFAFilter::createBufferSinkFilter(AVFilterGraph* filterGraph,AVFilterContext **ctx,const char *name)
{
    //abuffersink = FFmpeg 音频输出滤镜
    const AVFilter* sinkFilter = avfilter_get_by_name("abuffersink");
    //创建输出口（调用通用函数）
    *ctx = createFilter(filterGraph,sinkFilter, name, nullptr);

    // 设置输出格式
    enum AVSampleFormat fmts[] = { AV_SAMPLE_FMT_FLTP, AV_SAMPLE_FMT_NONE };
    av_opt_set_int_list(bufferSinkCtx, "sample_fmts", fmts,
                        AV_SAMPLE_FMT_NONE, AV_OPT_SEARCH_CHILDREN);
}

// 创建音量滤镜
void FFAFilter::createVolumeFilter(AVFilterGraph* filterGraph,AVFilterContext** ctx, double gain, const char* name)
{
    const AVFilter* volumeFilter = avfilter_get_by_name("volume");
    if (!volumeFilter) {
        throw std::runtime_error("volume filter not found");
    }

    //拼接滤镜参数
    char args[64];
    snprintf(args, sizeof(args), "volume=%.2f:eval=frame", gain);

    //在滤镜流水线（filterGraph）里，创建一个具体的滤镜实例，并给它设置参数。
    int ret = avfilter_graph_create_filter(ctx, volumeFilter, name, args, nullptr, filterGraph);
    if (ret < 0) {
        printError(ret);
        throw std::runtime_error("Failed to create volume filter: " + std::string(name));
    }
}

//只处理一路音频（要么系统声音、要么麦克风，不混音），只做音量调节，然后输出。
void FFAFilter:: initSingleFilter(AVCodecContext* codecCtx,AVStream* stream,int type)
{
    //index：0 = 系统背景声音 / 1 = 麦克风
    size_t index = (type == AUDIO) ? 0 : 1;

    //创建一条新的滤镜流水线，不和混音那条共用。
    singleFilterGraph[index] = avfilter_graph_alloc();
    if (!singleFilterGraph[index]) {
        throw std::runtime_error("Failed to allocate filter graph");
    }

    // 创建输入缓冲区滤镜
    const std::string bufferFilterName = "single_in" + std::to_string(index);
    createBufferFilter(singleFilterGraph[index], &singleBufferCtx[index], codecCtx, stream, bufferFilterName.c_str());

    //创建音量滤镜
    const std::string volumeFilterName = "single_volume" + std::to_string(index);
    double volume = (type == AUDIO) ? audioVolume : microphoneVolume;
    createVolumeFilter(singleFilterGraph[index], &singleVolumeCtx[index],volume ,volumeFilterName.c_str());

    // 创建输出sink滤镜，处理完的音频从这里输出。
    const std::string sinkFilterName = "single_out" + std::to_string(index);
    createBufferSinkFilter(singleFilterGraph[index],&singleBufferSinkCtx[index],sinkFilterName.c_str());

    // 构建滤镜链
    linkFilters(singleBufferCtx[index], 0, singleVolumeCtx[index], 0);
    linkFilters(singleVolumeCtx[index],0,singleBufferSinkCtx[index],0);

    // 配置滤镜图
    avfilter_graph_set_auto_convert(singleFilterGraph[index], AVFILTER_AUTO_CONVERT_ALL);
    //avfilter_graph_config是滤镜链的「启动开关」
    int ret = avfilter_graph_config(singleFilterGraph[index], nullptr);

    if (ret < 0) {
        printError(ret);
        throw std::runtime_error("Filter graph config failed");
    }
}

//单路音频专用处理函数 只处理一路音频 → 走单路滤镜 → 音量调节 → 输出给编码
void FFAFilter::sendSingleFilter(AVFrame *frame, int64_t start,int64_t pauseTime,int type)
{
    std::lock_guard<std::mutex>lock(mutex);
    if(frame == nullptr){
        return;
    }

    size_t index = (type == AUDIO) ? 0 : 1;
    if(!singleFilterGraph[index]){
        if(index == 0){
            //系统声音
            initSingleFilter(aDecoder1->getCodecCtx(),aDecoder1->getStream(),AUDIO);
        }
        else{
            initSingleFilter(aDecoder2->getCodecCtx(),aDecoder2->getStream(),MICROPHONE);
        }
    }


    // 发送音频帧到滤镜图
    //往音频源滤镜（abuffer）里喂一帧数据，带标志位控制
    int ret = av_buffersrc_add_frame_flags(singleBufferCtx[index], frame, AV_BUFFERSRC_FLAG_KEEP_REF);
    if (ret < 0) {
        std::cerr << "Failed to send frame to singleBufferCtx" << std::endl;
        printError(ret);
        return;
    }

    // 循环读取所有处理后的帧
    while (true) {
        AVFrame* filterFrame = av_frame_alloc();
         // 从输出口取出处理好的音频
        ret = av_buffersink_get_frame(singleBufferSinkCtx[index], filterFrame);

        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
            av_frame_free(&filterFrame);
            break;
        }
        if (ret < 0) {
            //真正出错了（崩溃级错误）
            std::cerr << "Failed to get frame from sink" << std::endl;
            printError(ret);
            av_frame_free(&filterFrame);
        }

        encoderFrmQueue->enqueue(filterFrame);

        //调整时间戳
        auto end = av_gettime_relative();
        int64_t duration = 10 * (end - start);
        //pauseTime从暂停到恢复录制的时间
        filterFrame->pts = av_gettime_relative() + duration - pauseTime * 10;

        av_frame_unref(filterFrame);
        av_frame_free(&filterFrame);
    }

    av_frame_unref(frame);
    av_frame_free(&frame);
}


// 通用滤镜创建函数
AVFilterContext* FFAFilter::createFilter(AVFilterGraph* filterGraph,const AVFilter* filter,
                                         const char* name,
                                         const char* filterArgs)
{
    // 1. 创建滤镜实例指针
    AVFilterContext* ctx = nullptr;
    // 创建一个滤镜实例，并把它加入滤镜图（AVFilterGraph* filterGraph）统一管理。
    int ret = avfilter_graph_create_filter(&ctx, filter, name, filterArgs,
                                           nullptr, filterGraph);
    if (ret < 0) {
        printError(ret);
        throw std::runtime_error(std::string("Failed to create ") + name);
    }
    // 成功 → 返回创建好的滤镜实例
    return ctx;
}

// 安全链接滤镜
void FFAFilter::linkFilters(AVFilterContext* src, int srcPad,
                            AVFilterContext* dst, int dstPad)
{
    //把 src 的第srcPad路输出连接到 dst 的第dstPad路输入
    int ret = avfilter_link(src, srcPad, dst, dstPad);
    if (ret < 0) {
        printError(ret);
        throw std::runtime_error("Filter linking failed");
    }
}


void FFAFilter::printError(int ret)
{
    char errorBuffer[AV_ERROR_MAX_STRING_SIZE];
    int res = av_strerror(ret, errorBuffer, sizeof errorBuffer);
    if (res < 0) {
        std::cerr << "Unknow Error!" << std::endl;
    }
    else {
        std::cerr << "Error:" << errorBuffer << std::endl;
    }
}
