#ifndef _MMAP_BUFFER_H_
#define _MMAP_BUFFER_H_

#include <cstddef>

struct MMAPBuffer {
    void* start = nullptr;
    size_t length = 0;
};

#endif
