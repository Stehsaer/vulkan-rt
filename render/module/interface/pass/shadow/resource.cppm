export module render.pass.shadow:resource;

import common;
import glm;
import graphics;
import graphics.render_sched;
import std.compat;
import vulkan;

namespace render
{
	///
	/// @brief Shadow resource
	///
	struct ShadowResource
	{
		// Temporary buffer format. For clamping
		static constexpr auto TEMP_FORMAT = vk::Format::eR8Unorm;

		// Raw visibility format. 16-bit for best quality
		static constexpr auto VISIBILITY_FORMAT = vk::Format::eR16Unorm;

		// Intermediate texture format for denoise.
		// R = value
		// G = variance
		static constexpr auto DENOISE_FORMAT = vk::Format::eR16G16Unorm;

		// Upsample bit-mask format
		static constexpr auto UPSAMPLE_BITMASK_FORMAT = vk::Format::eR8Uint;

		using Attachment = graphics::RenderAttachmentHandle;

		glm::u32vec2 full_extent, half_extent;

		Attachment init_sample;              // Initial sampling
		Attachment spatial_mean;             // Spatial mean
		Attachment spatial_stddev;           // Spatial stddev
		Attachment filtered_spatial_stddev;  // Filtered/Dilated spatial stddev
		Attachment history;                  // History visibility
		std::vector<Attachment> denoise;     // Denoise passes textures
		Attachment upsample_bitmask;         // Upsample bitmask
		Attachment full_shadow;              // Fullres visibility result

		///
		/// @brief Create shadow resource
		///
		/// @param denoise_pass_count Number of denoise passes
		///
		[[nodiscard]]
		static std::expected<ShadowResource, Error> create(
			const graphics::Context& context,
			graphics::RenderPlan& plan,
			glm::u32vec2 full_extent,
			uint32_t denoise_pass_count
		) noexcept;
	};
}
