#ifndef _CAMERA_BUFFER_H_
#define _CAMERA_BUFFER_H_

#include <cstdint>
#include <iostream>
#include <libdrm/drm_fourcc.h>

struct CameraBuffer {
    CameraBuffer() {}
    int fd = -1;
    int offset = -1;
    int length = -1;
    unsigned int width = 0;
    unsigned int height = 0;
    unsigned int stride = 0;
    int encoding = 0;
    int range = 0;
    int fourcc = DRM_FORMAT_INVALID;
    uint64_t modifier = DRM_FORMAT_MOD_INVALID;
    unsigned int texture = 0;

    void debug_info() {
        std::cerr << "CameraBuffer::debug_info(): " << std::endl;
        std::cerr << "{ fd: " << fd << std::endl;
        std::cerr << "  offset: " << offset << std::endl;
        std::cerr << "  length: " << length << std::endl;
        std::cerr << "  width: " << width << std::endl;
        std::cerr << "  height: " << height << std::endl;
        std::cerr << "  stride: " << stride << std::endl;
        std::cerr << "  encoding: " << encoding << std::endl;
        std::cerr << "  range: " << range << std::endl;
        std::cerr << "  fourcc: " << fourcc << std::endl;
        std::cerr << "  modifier: " << modifier << std::endl;
        std::cerr << "  encoding: " << encoding << std::endl;
        std::cerr << "  texture: " << texture << std::endl;
        std::cerr << "}" << std::endl;
        std::cerr << std::endl;
    }
};

#endif //_CAMERA_BUFFER_H_
