#include "ffaframequeue.h"

#define MAX_FRAME_SIZE 3

FFAFrameQueue::FFAFrameQueue()
    : m_stop(false) {
}

FFAFrameQueue::~FFAFrameQueue() {
    close();
}

// 数据帧入队
void FFAFrameQueue::enqueue(AVFrame* srcFrame) {
    std::unique_lock<std::mutex> lock(mutex);
//    if(frmQueue.size() == MAX_FRAME_SIZE){
//        av_frame_unref(srcFrame);
//        return;
//    }
    cond.wait(lock, [this]() { return frmQueue.size() < MAX_FRAME_SIZE || m_stop.load(); });

    if (m_stop.load()) {
        av_frame_unref(srcFrame);
        return;
    }

    AVFrame* destFrame = av_frame_alloc();
    if (!destFrame) {
        av_frame_unref(srcFrame);
        return;
    }
    av_frame_move_ref(destFrame, srcFrame);
    av_frame_unref(srcFrame);
    frmQueue.push(destFrame);
    cond.notify_one();
}

//往【音频帧队列】里推入一个空的、无效的 AVFrame 空包
void FFAFrameQueue::enqueueNull() {
    std::unique_lock<std::mutex> lock(mutex);
    cond.wait(lock, [this]() { return frmQueue.size() < MAX_FRAME_SIZE || m_stop.load(); });

    if (m_stop.load()) {
        return;
    }

    AVFrame* frame = av_frame_alloc();
    if (frame) {
        frame->data[0] = nullptr;
        frame->data[1] = nullptr;
        frame->data[2] = nullptr;
        frmQueue.push(frame);
        cond.notify_one();
    }
}

//清空队列里所有残留的旧帧 → 全部释放内存 → 最后唤醒一个线程防止卡死
void FFAFrameQueue::flushQueue(){
    std::lock_guard<std::mutex>lock(mutex);
    while(1){
        AVFrame *frame = peekQueue();
        if(frame == nullptr){
            break;
        }
        frmQueue.pop();
        av_frame_unref(frame);
        av_frame_free(&frame);
    }
    cond.notify_one();
    //    std::cerr<<"flush aframe Queue!"<<std::endl;
}

void FFAFrameQueue::close()
{
    wakeAllThread();
    clearQueue();
}

void FFAFrameQueue::start()
{
    m_stop = false;
}

//偷看一眼队列的第一个元素，但不把它从队列里拿走！
AVFrame* FFAFrameQueue::peekQueue()
{
    return frmQueue.empty() ? nullptr: frmQueue.front();
}


AVFrame* FFAFrameQueue::dequeue() {
    std::unique_lock<std::mutex> lock(mutex);
    if(m_stop){
        return nullptr;
    }
    cond.wait(lock, [this]() { return !frmQueue.empty() || m_stop.load(); });

    if (m_stop.load()) {
        return nullptr;
    }

    AVFrame* frame = frmQueue.front();
    frmQueue.pop();
    cond.notify_one();
//    std::cout <<"audio frame queue size:" << frmQueue.size() << std::endl;
    return frame;
}

void FFAFrameQueue::wakeAllThread() {
    m_stop.store(true, std::memory_order_release);
    cond.notify_all();
}

void FFAFrameQueue::clearQueue() {
    std::lock_guard<std::mutex> lock(mutex);
    while (!frmQueue.empty()) {
        AVFrame* frame = frmQueue.front();
        frmQueue.pop();
        if (frame) {
            av_frame_unref(frame);
            av_frame_free(&frame);
        }
    }
}
