#ifndef _MMAP_BUFFER_H_
#define _MMAP_BUFFER_H_

struct MMAPBuffer {
    void* start = nullptr;
    int length;
};

#endif
