#ifndef _STREAM_DESTINATION_H_
#define _STREAM_DESTINATION_H_

enum class StreamDestination {
    None,
    RTMP,
    UDPRTP,
    WS,
};


enum class AudioType {
    None,
    AAC,
    OPUS,
};

#endif
