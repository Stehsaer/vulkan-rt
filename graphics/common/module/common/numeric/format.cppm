export module graphics:numeric.format;

import vulkan;

export namespace graphics
{
	///
	/// @brief Returns image aspect derived from format
	///
	/// @param format Image format
	/// @return Derived image aspect flags
	///
	constexpr vk::ImageAspectFlags aspect_of_format(vk::Format format) noexcept
	{
		if (vk::hasRedComponent(format)
			|| vk::hasGreenComponent(format)
			|| vk::hasBlueComponent(format)
			|| vk::hasAlphaComponent(format))
			return vk::ImageAspectFlagBits::eColor;

		vk::ImageAspectFlags flags;
		if (vk::hasDepthComponent(format)) flags |= vk::ImageAspectFlagBits::eDepth;
		if (vk::hasStencilComponent(format)) flags |= vk::ImageAspectFlagBits::eStencil;

		return flags;
	}
}
