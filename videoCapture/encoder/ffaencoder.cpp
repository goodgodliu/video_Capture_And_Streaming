#include "ffaencoder.h"
#include"queue/ffaframequeue.h"
#include"queue/ffapacketqueue.h"

FFAEncoder::FFAEncoder()
{

}

FFAEncoder::~FFAEncoder()
{
    close();
}

void FFAEncoder::init(FFAPacketQueue *pktQueue_){
    pktQueue = pktQueue_;
}

void FFAEncoder::close()
{
    std::lock_guard<std::mutex>lock(mutex);
    if(codecCtx){
        avcodec_free_context(&codecCtx);
        codecCtx = nullptr;
    }
    if(aPars){
        delete aPars;
        aPars = nullptr;
    }

    clearPendingFrame();
}

void FFAEncoder::wakeAllThread()
{
    if(pktQueue){
        pktQueue->wakeAllThread();
    }
}

void FFAEncoder::initAudio(AVFrame *frame)
{
    std::lock_guard<std::mutex>lock(mutex);

    aPars = new FFAEncoderPars();
    aPars->biteRate = 64 * 1024; //64k
    aPars->nbChannel = frame->ch_layout.nb_channels;
    aPars->sampleRate = frame->sample_rate;
    aPars->audioFmt = AV_SAMPLE_FMT_FLTP;

    const AVCodec* codec = avcodec_find_encoder(AV_CODEC_ID_AAC);
    if(codec == nullptr){
        std::cerr << "Find AAC Codec Fail !" << std::endl;
        return;
    }

    codecCtx = avcodec_alloc_context3(codec);
    if(codecCtx == nullptr){
        std::cerr << "Alloc CodecCtx Fail !" << std::endl;
        return;
    }

    codecCtx->bit_rate = aPars->biteRate;
    codecCtx->ch_layout.nb_channels = aPars->nbChannel;
    av_channel_layout_default(&codecCtx->ch_layout,aPars->nbChannel);
    codecCtx->sample_rate = aPars->sampleRate;
    codecCtx->sample_fmt = aPars->audioFmt;
    codecCtx->time_base = AVRational{1 ,aPars->sampleRate};
    codecCtx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;

    int ret = avcodec_open2(codecCtx,codec,nullptr);
    if(ret < 0){
        printError(ret);
        return;
    }
}
/**
 * @brief 从缓存的 pendingFrame 中构造一个完整的 AVFrame 用于编码
 * @return 构造好的 AVFrame，外部使用完需要释放
 * @details 把缓存的零散音频数据拼成一帧完整数据，交给编码器编码
 */
AVFrame* FFAEncoder::createFrameFromPending() {
    AVFrame* frame = av_frame_alloc();
    frame->format = codecCtx->sample_fmt;
    frame->ch_layout =  codecCtx->ch_layout; // 3. 设置声道布局（从编码器上下文拷贝）
    frame->ch_layout.nb_channels = codecCtx->ch_layout.nb_channels;// 4. 明确声道数量（冗余保证，防止声道数错误）
    frame->sample_rate = codecCtx->sample_rate;
    frame->nb_samples = pendingFrame.samples;  // 6. 设置这一帧包含多少个采样点（来自缓存 pendingFrame）
    frame->pts = pendingFrame.next_pts; // 7. 设置时间戳 PTS（来自缓存帧记录的时间戳）

    av_frame_get_buffer(frame, 0); // 8. 为 frame 分配实际存储音频数据的内存缓冲区
    // 9. 把 pendingFrame 里缓存的音频数据 拷贝 到 AVFrame 中
    for (int ch = 0; ch < frame->ch_layout.nb_channels; ++ch) {
        // 每个通道的数据逐字节拷贝
        memcpy(frame->data[ch], pendingFrame.data[ch].data(), pendingFrame.samples * av_get_bytes_per_sample(codecCtx->sample_fmt));
    }
    return frame;
}

void FFAEncoder::clearPendingFrame()
{
    pendingFrame.next_pts = 0;
    pendingFrame.samples = 0;
    // 遍历 8 个通道的缓存，清空每个通道的 vector 数据
    for (auto& channel : pendingFrame.data) {
        channel.clear();
    }
}

int FFAEncoder::encode(AVFrame *frame, int streamIndex, int64_t pts, AVRational timeBase)
{
    std::lock_guard<std::mutex>lock(mutex);

    if(frame == nullptr || codecCtx == nullptr) {
        std::cout << "nullptr" << std::endl;
        return 0;
    }

    int frame_size = codecCtx->frame_size;
    int input_samples = frame->nb_samples;
    int bytes_per_sample = av_get_bytes_per_sample(codecCtx->sample_fmt);//记录每个采样点大小，单位bit
    //    int64_t initial_pts = av_rescale_q(pts, timeBase, codecCtx->time_base);

    // 合并缓存数据和新数据
    std::vector<uint8_t> merged_data[8];
    int total_samples = pendingFrame.samples + input_samples; //新采样点等于上次剩下没编码的缓存数据（pendingFrame）+这次新来的数据

    // 1. 将缓存数据复制到合并缓冲区
    for (int ch = 0; ch < codecCtx->ch_layout.nb_channels; ++ch) {
        merged_data[ch].resize(total_samples * bytes_per_sample); //给合并缓冲区开辟空间
        if (pendingFrame.samples > 0) {
            //如果存在旧采样点，先把旧采样点数据移到开辟的空间中
            memcpy(merged_data[ch].data(),
                   pendingFrame.data[ch].data(),
                   pendingFrame.samples * bytes_per_sample);
        }
        // 2. 追加新数据
        memcpy(merged_data[ch].data() + pendingFrame.samples * bytes_per_sample,
               frame->data[ch],
               input_samples * bytes_per_sample);
    }

    // 计算能生成多少完整帧
    /*
    frame_size = 1024
    总采样 = 2500
    完整帧 = 2500 / 1024 = 2 帧
    剩余 = 452 采样（缓存）
    */
    int total_full_frames = total_samples / frame_size;
    int remaining_samples = total_samples % frame_size;

    // 3. 处理完整帧
    for (int i = 0; i < total_full_frames; ++i) {
        AVFrame* sub_frame = av_frame_alloc();
        sub_frame->format = codecCtx->sample_fmt; // 采样格式（如fltp）
        sub_frame->ch_layout = codecCtx->ch_layout; // 声道布局
        sub_frame->ch_layout.nb_channels = codecCtx->ch_layout.nb_channels; // 声道数
        sub_frame->sample_rate = codecCtx->sample_rate; // 采样率（44100/48000）
        sub_frame->nb_samples = frame_size; // 固定采样数（1024）
        sub_frame->pts = pendingFrame.next_pts + i * frame_size; // 时间戳

        av_frame_get_buffer(sub_frame, 0);// 给这一帧分配内存

        // 复制数据到子帧
        for (int ch = 0; ch < sub_frame->ch_layout.nb_channels; ++ch) {
            uint8_t* src = merged_data[ch].data() + i * frame_size * bytes_per_sample;
            memcpy(sub_frame->data[ch], src, frame_size * bytes_per_sample);
        }

        // 发送到编码器
        avcodec_send_frame(codecCtx, sub_frame);
        av_frame_free(&sub_frame);

        // 接收编码后的包
        while (1) {
            AVPacket* pkt = av_packet_alloc();
            int ret = avcodec_receive_packet(codecCtx, pkt);

            if (ret == AVERROR(EAGAIN)) {
                av_packet_free(&pkt);
                break;
            } else if (ret < 0) {
                av_packet_free(&pkt);
                return -1;
            }

            pkt->stream_index = streamIndex;
            pktQueue->enqueue(pkt);
            av_packet_free(&pkt);
        }
    }

    // 4. 更新缓存
    pendingFrame.next_pts = pendingFrame.next_pts + total_full_frames * frame_size;
    pendingFrame.samples = remaining_samples;
    for (int ch = 0; ch < codecCtx->ch_layout.nb_channels; ++ch) {
        pendingFrame.data[ch].resize(remaining_samples * bytes_per_sample);
        if (remaining_samples > 0) {
            uint8_t* src = merged_data[ch].data() + total_full_frames * frame_size * bytes_per_sample;
            memcpy(pendingFrame.data[ch].data(), src, remaining_samples * bytes_per_sample);
        }
    }


    return 0;
}

FFAEncoderPars* FFAEncoder::getEncoderPars()
{
    std::lock_guard<std::mutex>lock(mutex);
    return aPars;
}

AVCodecContext *FFAEncoder::getCodecCtx()
{
    //这里加锁会死锁，getCodecCtx () 只是返回一个 “指针地址”，不是在 “修改 / 使用” 编码器，所以不需要加锁。
//    std::lock_guard<std::mutex>lock(mutex);
    return codecCtx;
}


void FFAEncoder::printError(int ret)
{
    char errorBuffer[AV_ERROR_MAX_STRING_SIZE];
    int res = av_strerror(ret,errorBuffer,sizeof errorBuffer);
    if(res < 0){
        std::cerr << "Unknow Error!" << std::endl;
    }
    else{
        std::cerr << "Error:" << errorBuffer << std::endl;
    }
}
