export module graphics.trace:phy_device;

import container.debug_trace;
import vulkan;

export namespace graphics
{
	///
	/// @brief Generate a trace for physical device
	///
	/// @param phy_device Vulkan physical device
	/// @return Trace
	///
	[[nodiscard]]
	debug::Trace trace_phy_device(const vk::raii::PhysicalDevice& phy_device) noexcept;
}
