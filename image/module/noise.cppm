export module image:noise;

import :image;

namespace image
{
	///
	/// @brief Acquire a 128x128 blue noise image in 16-bit RGBA format. Embedded in the binary.
	///
	/// @return Blue noise image or an error
	///
	export [[nodiscard]]
	std::expected<Image<Format::Unorm16, Layout::RGBA>, Error> get_blue_noise() noexcept;

	/// @brief Spatiotemporal blue noise, accessible directly as raw data
	/// @details 64 spatiotemporal blue noise textures, each 128x128 pixels
	///
	/// @note
	/// - Asset is taken from https://github.com/NVIDIA-RTX/STBN/blob/main/Assets/STBN.zip, flattened and
	/// embedded as raw pixels
	/// - See paper: https://arxiv.org/abs/2112.09629
	/// - See article:
	/// https://developer.nvidia.com/blog/rendering-in-real-time-with-spatiotemporal-blue-noise-textures-part-2/
	export extern const std::span<const glm::u8vec2> stbn_noise;

	///
	/// @brief Uniform disk noise. 128 x 128 x 32
	/// @details Generated using https://github.com/electronicarts/fastnoise. Optimized for Box 5
	///
	export extern const std::span<const glm::u8vec2> uniform_disk;
}
