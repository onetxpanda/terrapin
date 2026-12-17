#ifndef _DMABUF_BUFFER_H_
#define _DMABUF_BUFFER_H_

#include <iostream>
#include <linux/videodev2.h>

struct DMABufBuffer {
    v4l2_buffer buf = {};
    v4l2_plane planes[VIDEO_MAX_PLANES] = {};

    int fd = -1;
    int plane_pitch = -1;
    int uv_offset = 0;
    int sizeimage = 0;
    int offset = 0;

    bool force_keyframe = false;

    int index = -1;

    void debug_info() {
        std::cerr << "DMABufBuffer::debug_info(): " << std::endl;
        std::cerr << "{ fd: " << fd << std::endl;
        std::cerr << "  plane_pitch: " << plane_pitch << std::endl;
        std::cerr << "  uv_offset: " << uv_offset << std::endl;
        std::cerr << "  sizeimage: " << sizeimage << std::endl;
        std::cerr << "  offset: " << offset << std::endl;
        std::cerr << "  index: " << index << std::endl;
        std::cerr << "  buf: " << buf.flags << std::endl;
        std::cerr << "}" << std::endl;
        std::cerr << std::endl;
    }
};

#endif
