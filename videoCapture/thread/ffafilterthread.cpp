#include "ffafilterthread.h"
#include"queue/ffaframequeue.h"
#include"filter/ffafilter.h"
#include"capture/ffcapturecontext.h"
#include"clock/ffglobalclock.h"

using namespace FFCaptureContextType;
FFAFilterThread::FFAFilterThread()
{
    encoderFlag.store(false);
    audioFlag.store(false);
    microphoneFlag.store(false);
    pauseFlag.store(false);

    pauseTime = 0;
    lastPauseTime = 0;
}

FFAFilterThread::~FFAFilterThread()
{
    if(audioFrame){
        av_frame_free(&audioFrame);
    }
    if(microphoneFrame){
        av_frame_free(&microphoneFrame);
    }
}

// 打开指定类型的音频源（系统音频 / 麦克风）
void FFAFilterThread::openAudioSource(int audioType)
{
    // 1. 唤醒所有等待在条件变量 cond 上的线程
    // 让阻塞的音频处理线程立刻醒来，处理新开启的音频源
    cond.notify_all();
    // 将传入的整数类型，强转为定义好的枚举类型
    enum demuxerType type = static_cast<demuxerType>(audioType);
    //如果是系统音频输入
    if(type == AUDIO){
        // 设置「系统音频标志」为 true（原子操作，线程安全）
        audioFlag.store(true,std::memory_order_seq_cst);
    }
    // 判断音频源类型为麦克风
    else if(type == MICROPHONE){
        microphoneFlag.store(true,std::memory_order_seq_cst);
    }

}

void FFAFilterThread::closeAudioSource(int audioType)
{
    cond.notify_all();
    enum demuxerType type = static_cast<demuxerType>(audioType);
    if(type == AUDIO){
        audioFlag.store(false,std::memory_order_seq_cst);
    }
    else if(type == MICROPHONE){
        microphoneFlag.store(false,std::memory_order_seq_cst);
    }

}

/**
 * @brief 初始化音频滤镜线程的核心依赖对象
 * @param frmQueue1_ 系统音频帧队列（输入源1）
 * @param frmQueue2_ 麦克风音频帧队列（输入源2）
 * @param filter_ 音频滤镜处理对象（混音、音量调节）
 */
void FFAFilterThread::init(FFAFrameQueue *frmQueue1_, FFAFrameQueue* frmQueue2_, FFAFilter *filter_)
{
    frmQueue1 = frmQueue1_;
    frmQueue2 = frmQueue2_;
    filter = filter_;
}

// 启动音频编码/滤镜处理线程
void FFAFilterThread::startEncoder()
{
    cond.notify_all();
    // 原子方式设置编码器启动标志 = true
    encoderFlag.store(true,std::memory_order_seq_cst);
}

// 功能：停止音频编码器线程，重置所有运行状态
void FFAFilterThread::stopEncoder()
{
    cond.notify_all();
    encoderFlag.store(false,std::memory_order_seq_cst);
    pauseFlag.store(false);
    // 重置累计暂停时长 → 恢复初始值0
    pauseTime = 0;
    // 重置上一次暂停时间戳 → 恢复初始值0
    lastPauseTime = 0;
}

// 功能：切换【暂停】 / 【恢复】状态
// 同时计算【累计暂停总时长】，用于音视频同步时修正时间戳
void FFAFilterThread::pauseEncoder()
{

    std::lock_guard<std::mutex>lock(mutex);
    //判断当前状态 如果【正在暂停】 -> 执行【恢复】操作
    if(pauseFlag.load()){
        // 计算：从上次暂停到现在，过去了多少微秒，并累加到总暂停时长
        pauseTime +=  av_gettime_relative() - lastPauseTime;
        // 将暂停标志设置为false，表示暂停终止
        pauseFlag.store(false);
    }
    // 3. 当前状态：如果【正在播放】 -> 执行【暂停】操作
    else{
        // 设置标志：开始暂停
        pauseFlag.store(true);
        // 记录：暂停开始的时间点（时间戳）
        lastPauseTime = av_gettime_relative();
    }
}

// 功能：设置【系统音频】的播放音量
void FFAFilterThread::setAudioVolume(double value)
{
    if(filter){
        // 判断：如果 系统音频 和 麦克风 【同时都开启】
        if(audioFlag.load() && microphoneFlag.load()){
            // 同时混音时：调用通用接口，单独设置系统音频音量
            // value: 系统音量  |  -1: 代表不修改麦克风音量
            filter->setVolume(value,-1);
        }
        // 3. 否则 仅开启系统音频 只调系统音量就可以了
        else{
            // 单路音频时：直接调用专门设置系统音量的接口
            filter->setAudioVolume(value);
        }
    }
}

void FFAFilterThread::setMicrophoneVolume(double value)
{
    if(filter){
        if(audioFlag.load() && microphoneFlag.load()){
            filter->setVolume(-1,value);
        }
        else{
            filter->setMicrophoneVolume(value);
        }
    }
}

bool FFAFilterThread::peekStart()
{
    return encoderFlag.load();
}

void FFAFilterThread::wakeAllThread()
{
    if(frmQueue1){
        frmQueue1->wakeAllThread();
    }
    if(frmQueue2){
        frmQueue2->wakeAllThread();
    }
}

// 线程主函数（线程启动后自动进入这里）
void FFAFilterThread::run()
{
    while(!m_stop){
        // 读取所有状态标志（线程安全）
        bool microphoneActive = microphoneFlag.load(std::memory_order_seq_cst);
        bool audioActive = audioFlag.load(std::memory_order_seq_cst);
        bool encoderActive = encoderFlag.load(std::memory_order_seq_cst);
        bool pauseActive = pauseFlag.load(std::memory_order_seq_cst);

        //        std::cout << "pause :" <<pauseActive << std::endl;

        //判断 麦克风 系统音频源 和 解码线程 是否 全都没有开启
        if(!microphoneActive && !audioActive && !encoderActive){
            std::unique_lock<std::mutex> lock(mutex);
            //休眠100ms
            cond.wait_for(lock,std::chrono::milliseconds(100));
            continue; // 重新读取所有标志
        }

        //获取当前时间戳（用于音视频同步）
        int64_t start = av_gettime_relative() * 10;

        // 系统音频和麦克风都开启时  进行混音：【声卡】 + 【麦克风】
        if(audioActive && microphoneActive){
            // 分别从队列取出 系统音频帧 + 麦克风帧
            audioFrame = frmQueue1->dequeue();
            microphoneFrame = frmQueue2->dequeue();

            //如果【正在编码】且【不暂停】 → 正常处理音频
            if(encoderActive && !pauseActive){
                //把两路音频进行混音
                int ret = filter->sendFilter(audioFrame, microphoneFrame, start,pauseTime);
                if(ret < 0){
                    std::cerr << "FilterThread Fail !" << std::endl;
                    m_stop = true;
                }
            }
            // 如果【未进行编码】或 处于【暂停】状态 → 直接释放帧，不处理
            else{
                if(audioFrame){
                    av_frame_unref(audioFrame);
                    av_frame_free(&audioFrame);
                }
                if(microphoneFrame){
                    av_frame_unref(microphoneFrame);
                    av_frame_free(&microphoneFrame);
                }
            }
        }
        // 仅系统音频开启 仅处理【声卡】音频输入源
        else if(audioActive){
            audioFrame = frmQueue1->dequeue();
            if(encoderActive && !pauseActive){
                //                filter->sendFrame(audioFrame, start);
                //调用单路音频专用处理函数 只处理一路音频
                filter->sendSingleFilter(audioFrame, start,pauseTime,AUDIO);
            }
            else{
                if(audioFrame){
                    av_frame_unref(audioFrame);
                    av_frame_free(&audioFrame);
                }
            }
        }
        // 仅仅麦克风开启 处理【麦克风】音频输入源
        else if(microphoneActive){
            microphoneFrame = frmQueue2->dequeue();
            if(encoderActive && !pauseActive){
                //                filter->sendFrame(microphoneFrame, start);
                filter->sendSingleFilter(microphoneFrame, start,pauseTime,MICROPHONE);
            }
            else{
                if(microphoneFrame){
                    av_frame_unref(microphoneFrame);
                    av_frame_free(&microphoneFrame);
                }
            }
        }
        // 静音包 当没有任何声音输入时，自动生成静音帧，保证音频编码不中断、不卡顿、时间轴不乱
        else{
            // 判断：编码器正在工作 + 未暂停 → 才需要填充静音
            if(encoderActive && !pauseActive){
                // 生成一个标准的静音音频帧
                AVFrame* muteFrame = generateMuteFrame();
                // 把静音帧送入滤镜 → 最终送给编码器
                filter->sendFrame(muteFrame, start,pauseTime);
            }
        }
    }
}

//生成静音音频帧
AVFrame *FFAFilterThread::generateMuteFrame()
{
    AVFrame* frame = av_frame_alloc();

    frame->format = FF_SAMPLE_FMT;  // 音频采样格式（如fltp/s16等，宏定义）
    frame->sample_rate = FF_SAMPLE_RATE;
    frame->nb_samples = 1024;
    //由2声道 获取默认声道布局
    av_channel_layout_default(&frame->ch_layout,2);

    //分配内存缓冲区
    int ret = av_frame_get_buffer(frame,0);
    if(ret < 0){
        std:: cerr <<"get mute Frame buffer error" << std::endl;
        av_frame_free(&frame);
        return nullptr;
    }

    // 将分配好的缓冲区**全部填充为静音数据**（无声）
    // 参数：数据指针、起始偏移、采样点数、声道数、采样格式
    ret = av_samples_set_silence(frame->extended_data,0,frame->nb_samples,frame->ch_layout.nb_channels,FF_SAMPLE_FMT);
    if(ret < 0){
        std::cerr << "Set Samples Silence Fail !" << std::endl;
        av_frame_free(&frame);
        return nullptr;
    }

    return frame;
}
