#ifndef FFPLAYERCONTEXT_H
#define FFPLAYERCONTEXT_H

class FFVRender;

class FFADecoderThread;
class FFVDecoderThread;

class FFDemuxerThread;

class FFPlayerWindow;

class FFAPacketQueue;
class FFVPacketQueue;

class FFAFrameQueue;
class FFVFrameQueue;

class FFDemuxer;
class FFADecoder;
class FFVDecoder;

//记录解封装，解码所需要的结构体
struct FFPlayerContext
{
    FFPlayerContext(){

        aDecoderThread = nullptr;
        vDecoderThread = nullptr;

        demuxerThread = nullptr;

        aPktQueue = nullptr;
        vPktQueue = nullptr;

        aFrmQueue = nullptr;
        vFrmQueue = nullptr;

        demuxer = nullptr;

        vDecoder = nullptr;
    }

    FFADecoderThread* aDecoderThread;
    FFVDecoderThread* vDecoderThread;

    FFDemuxerThread* demuxerThread;

    FFAPacketQueue* aPktQueue;
    FFVPacketQueue* vPktQueue;

    FFAFrameQueue* aFrmQueue;
    FFVFrameQueue* vFrmQueue;

    FFDemuxer* demuxer;
    FFADecoder* aDecoder;
    FFVDecoder* vDecoder;
    FFVRender* vRender;
};



#endif // FFPLAYERCONTEXT_H
