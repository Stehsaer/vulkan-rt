export module graphics:view.attachment;

import vulkan;

export namespace graphics
{
	///
	/// @brief Generic attachment reference struct
	///
	struct AttachmentView
	{
		vk::Format format = vk::Format::eUndefined;
		vk::Image image = nullptr;
		vk::ImageView view = nullptr;
	};
}
