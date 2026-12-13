///
/// @brief Auxiliary resources
///
export module main.aux_resource;

import common;
import graphics;
import graphics.noise_3d;
import std;
import vulkan;

///
/// @brief Auxiliary resources
///
export struct AuxResource
{
	graphics::Image exposure_mask;           // Exposure mask
	vk::raii::ImageView exposure_mask_view;  // Image view of exposure mask

	graphics::Noise3D disk_noise;

	///
	/// @brief Create auxiliary resource
	///
	/// @param context Graphics context
	/// @return Created resource or error
	///
	[[nodiscard]]
	static std::expected<AuxResource, Error> create(const graphics::Context& context) noexcept;
};
