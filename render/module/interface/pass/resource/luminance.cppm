///
/// @brief Luminance image, the primary HDR framebuffer
///
export module render.pass.resource.luminance;

import common;
import glm;
import graphics;
import graphics.render_sched;
import vulkan;

export namespace render
{
	///
	/// @brief Luminance image, used as the primary HDR framebuffer
	///
	struct LuminanceResource
	{
		static constexpr auto FORMAT = vk::Format::eR16G16B16A16Sfloat;

		glm::u32vec2 extent;
		graphics::RenderAttachmentHandle attachment;

		///
		/// @brief Create luminance resource
		///
		[[nodiscard]]
		static std::expected<LuminanceResource, Error> create(
			const graphics::Context& context,
			graphics::RenderPlan& plan,
			glm::u32vec2 extent
		) noexcept;
	};
}
