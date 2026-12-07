export module graphics.idle_barrier;

import vulkan;

export namespace graphics
{
	class IdleBarrier
	{
	  public:

		explicit IdleBarrier(const vk::raii::Device& device) :
			fn(device.getDispatcher()->vkDeviceWaitIdle),
			device(device)
		{}

		~IdleBarrier() noexcept
		{
			if (device) std::ignore = fn(device);
		}

	  private:

		PFN_vkDeviceWaitIdle fn;
		vk::Device device;

	  public:

		IdleBarrier(const IdleBarrier&) = default;
		IdleBarrier(IdleBarrier&&) = default;
		IdleBarrier& operator=(const IdleBarrier&) = default;
		IdleBarrier& operator=(IdleBarrier&&) = default;
	};
}
