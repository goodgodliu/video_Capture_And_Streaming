#include "ffopensourceevent.h"

using namespace FFCaptureContextType;

FFOpenSourceEvent::FFOpenSourceEvent(FFCaptureContext *captureCtx, FFCaptureContextType::demuxerType sourceType_,
                                     std::string const& url_,std::string const& format_)
    :FFEvent (captureCtx)
{
    // 先调用父类FFEvent的构造函数，把采集上下文传进去
    // 把外部传入的参数，保存到类的成员变量里
    sourceType = sourceType_;
    url = url_;
    format = format_;
    // 根据源类型，获取对应的索引号（多路源管理用）
    index = demuxerIndex[sourceType];
}

void FFOpenSourceEvent::work()
{
    init();
    start();

    std::cout << "source type :" << sourceType <<std::endl;
}

void FFOpenSourceEvent::init()
{
    //分支1：处理音频 / 麦克风
    if(sourceType == AUDIO || sourceType == MICROPHONE){
        // 1. 先关闭旧的音频解复用线程（防止重复启动）
        aDemuxerThread[index]->close();
        // 2. 初始化音频解复用器
        aDemuxer[index]->init(url,format,aPktQueue[index],nullptr,sourceType);
        // 3. 把解复用器绑定到解复用线程
        aDemuxerThread[index]->init(aDemuxer[index]);

        aDecoderThread[index]->close();
        aDecoder[index]->init(aDemuxer[index]->getAStream(),aFrmQueue[index]);
        aDecoderThread[index]->init(aDecoder[index],aPktQueue[index]);
    }
    //分支2：处理视频（非音频）
    else{
       vDemuxerThread[index]->close();
       vDemuxer[index]->init(url,format,nullptr,vPktQueue[index],sourceType);
       vDemuxerThread[index]->init(vDemuxer[index]);

       vDecoderThread[index]->close();
       vDecoder[index]->init(vDemuxer[index]->getVStream(),vFrmQueue[index]);
       vDecoderThread[index]->init(vDecoder[index],vPktQueue[index]);
    }

    std::cout << "init opensource" << std::endl;
}

void FFOpenSourceEvent::start()
{
    //音频 / 麦克风 启动流程
    if(sourceType == AUDIO || sourceType == MICROPHONE){
        aDemuxerThread[index]->wakeAllThread();
        aDemuxerThread[index]->start();

        aDecoderThread[index]->wakeAllThread();
        aDecoderThread[index]->start();

        aPktQueue[index]->start();
        aFrmQueue[index]->start();

        aFilterThread->openAudioSource(sourceType);
    }
    //视频源 启动流程
    else{
       vDemuxerThread[index]->wakeAllThread();
       vDemuxerThread[index]->start();

       vDecoderThread[index]->wakeAllThread();
       vDecoderThread[index]->start();

       vPktQueue[index]->start();
       vFrmQueue[index]->start();

       vFilterThread->openVideoSource(sourceType);
    }

    std::cout << "start opensource "<< std::endl;
}
