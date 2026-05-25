#include "ffadecoderthread.h"
#include"queue/ffapacketqueue.h"
#include"decoder/ffadecoder.h"
#include"queue/ffpacket.h"
#include"player/ffplayercontext.h"
#include"event/ffendevent.h"
#include"queue/ffeventqueue.h"
FFADecoderThread::FFADecoderThread()
{
    //将线程停止标志设置为true
    stopFlag = true;
}

FFADecoderThread::~FFADecoderThread()
{
    if(aPktQueue){
        delete aPktQueue;
        aPktQueue = nullptr;
    }
    if(aDecoder) {
        delete aDecoder;
        aDecoder = nullptr;
    }
    if(playerCtx){
        delete playerCtx;
        playerCtx = nullptr;
    }

}

void FFADecoderThread::init(FFADecoder *aDecoder_, FFAPacketQueue* aPktQueue_)
{
    aDecoder = aDecoder_;
    aPktQueue = aPktQueue_;

    // 3. 创建播放器上下文对象（全局状态管理）
    playerCtx = new FFPlayerContext();
    // 4. 让上下文持有当前解码线程的指针
    playerCtx->aDecoderThread = this;
    // 5. 让上下文也持有音频数据包队列指针
    playerCtx->aPktQueue = aPktQueue_;

}

void FFADecoderThread::wakeAllThread()
{
    if(aPktQueue){
        aPktQueue->wakeAllThread();
    }
    if(aDecoder){
        aDecoder->wakeAllThread();
    }
}

void FFADecoderThread::close()
{
    if(aDecoder){
        aDecoder->close();
    }
    stopFlag.store(true,std::memory_order_release);
}

bool FFADecoderThread::peekStop()
{
    return stopFlag.load(std::memory_order_acquire);
}

void FFADecoderThread::run()
{
    while(!m_stop){
        stopFlag.store(false,std::memory_order_release);
        //从packet包队列中取包
        FFPacket* pkt = aPktQueue->dequeue();
        if(pkt == nullptr){
            continue;
        }

        //序列号不匹配 → 说明执行了【拖动进度条(seek)】
        if(pkt->serial != aPktQueue->getSerial()){ //seek操作
            aPktQueue->flushQueue();
            aDecoder->flushQueue();

            aDecoder->flushDecoder();

            std::cerr<<"flush aDecoder"<<std::endl;
        }
        //正常包：开始解码
        else{
            // 判断：是不是文件结束空包->文件读取结束标记
            if(pkt->type == NULLP && pkt->packet.data == nullptr){ //读取完毕，冲刷解码器
//                m_stop = true;
                // 给解码器发送 nullptr，通知它：文件读完了，把剩余数据刷出来
                aDecoder->decode(nullptr);
                std::cerr<< "null apacket !"<< std::endl;
//                sendEndEvent();
                // 往队列放一个空标记，通知后续播放模块结束
                aDecoder->enqueueNull();
            }
            else{ //正常读取
                aDecoder->decode(&pkt->packet);

            }
            av_packet_unref(&pkt->packet);
            av_freep(&pkt);
        }
    }
}


