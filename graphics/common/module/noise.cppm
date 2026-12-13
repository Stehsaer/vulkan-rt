///
/// @brief Utility for 3D noise
///
///
export module graphics.noise_3d;

import common;
import glm;
import graphics;
import std;
import std.compat;
import vulkan;

export namespace graphics
{
	///
	/// @brief Dual-channel SNORM 3D noise
	///
	struct Noise3D
	{
		graphics::Image image;
		vk::raii::ImageView view;
		glm::u32vec3 size;

		///
		/// @brief Create 3D noise from 8-bit image data
		///
		/// @param data Image raw data
		/// @param size Size of the 3D noise, where Z being the time axis
		///
		static std::expected<Noise3D, Error> create(
			const graphics::Context& context,
			std::span<const std::byte> data,
			glm::u32vec3 size
		) noexcept;
	};
}
