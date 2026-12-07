export module graphics.stbn;

import common;
import graphics;
import std;
import vulkan;

export namespace graphics
{
	///
	/// @brief Spatiotemporal noise image
	/// @note See `image::stbn_data` for relevant information
	///
	struct STBN
	{
		graphics::Image image;
		vk::raii::ImageView view;

		static std::expected<STBN, Error> create(const graphics::Context& context) noexcept;
	};
}
