/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (C) 2023, Raspberry Pi Ltd
 *
 * dma_heaps.cpp - Helper class for dma-heap allocations.
 */

#include "dma_heaps.hpp"

#include <array>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <linux/dma-buf.h>
#include <linux/dma-heap.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace
{
/*
 * /dev/dma-heap/vidbuf_cached sym links to either the system heap (Pi 5) or the
 * CMA allocator (Pi 4 and below). If missing, fallback to the CMA allocator.
 */
const std::vector<const char *> heapNames
{
	"/dev/dma_heap/vidbuf_cached",
	"/dev/dma_heap/linux,cma",
};

} // namespace

DmaHeap::DmaHeap()
{
	for (const char *name : heapNames)
	{
		int ret = ::open(name, O_RDWR | O_CLOEXEC, 0);
		if (ret < 0)
		{
			std::cerr << "Failed to open " << name << ": " << strerror(errno) << std::endl;
			continue;
		}

		dmaHeapHandle_ = libcamera::UniqueFD(ret);
		break;
	}

	if (!dmaHeapHandle_.isValid())
		std::cerr << "Could not open any dmaHeap device" << std::endl;
}

DmaHeap::~DmaHeap()
{
}

libcamera::UniqueFD DmaHeap::alloc(const char *name, std::size_t size) const
{
	int ret;

	if (!name || !dmaHeapHandle_.isValid())
		return {};

	struct dma_heap_allocation_data alloc = {};

	alloc.len = size;
	alloc.fd_flags = O_CLOEXEC | O_RDWR;

	ret = ::ioctl(dmaHeapHandle_.get(), DMA_HEAP_IOCTL_ALLOC, &alloc);
	if (ret < 0)
	{
		std::cerr << "dmaHeap allocation failure for " << name << std::endl;
		return {};
	}

	libcamera::UniqueFD allocFd(alloc.fd);
	ret = ::ioctl(allocFd.get(), DMA_BUF_SET_NAME, name);
	if (ret < 0)
	{
		std::cerr << "dmaHeap naming failure for " << name << std::endl;
		return {};
	}

	return allocFd;
}
