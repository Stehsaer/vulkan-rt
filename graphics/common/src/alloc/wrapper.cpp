module;

#include <vk_mem_alloc.h>

module graphics;

namespace graphics::impl
{
	AllocatorWrapper::~AllocatorWrapper() noexcept
	{
		vmaDestroyAllocator(allocator);
	}

	ImageWrapper::~ImageWrapper() noexcept
	{
		vmaDestroyImage(allocator, image, allocation);
	}

	BufferWrapper::~BufferWrapper() noexcept
	{
		vmaDestroyBuffer(allocator, buffer, allocation);
	}
}
