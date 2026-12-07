///
/// @brief Auxiliary resources
///
export module main.aux_resource;

import common;
import graphics;
import graphics.stbn;
import std;
import vulkan;

///
/// @brief Auxiliary resources
///
export struct AuxResource
{
	graphics::Image exposure_mask;           // Exposure mask
	vk::raii::ImageView exposure_mask_view;  // Image view of exposure mask

	graphics::STBN stbn_noise;

	///
	/// @brief Create auxiliary resource
	///
	/// @param context Graphics context
	/// @return Created resource or error
	///
	[[nodiscard]]
	static std::expected<AuxResource, Error> create(const graphics::Context& context) noexcept;
};
