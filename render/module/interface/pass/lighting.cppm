///
/// @brief Lighting pass
/// @details This pass manages a dynamic rendering session, where lighting from different sources are added to
/// the HDR output
///
export module render.pass.lighting;

import common;
import glm;
import graphics;
import graphics.render_sched;
import render.pass.resource.luminance;
import vulkan;

namespace render
{
	///
	/// @brief Lighting Pass
	/// @details Provide a callback for `LightingPass::run` to run the pass
	///
	export class LightingPass
	{
	  public:

		///
		/// @brief Create lighting pass
		///
		/// @param usages Usages from the subpasses. No barriers are allowed inside dynamic rendering, thus
		/// they need to be registered in the lighting pass itself
		///
		[[nodiscard]]
		static std::expected<LightingPass, Error> create(
			const graphics::Context& context,
			graphics::RenderPlan& plan,
			const LuminanceResource& luminance,
			const std::span<const graphics::RenderImageViewUsage>& usages
		) noexcept;

		///
		/// @brief Run the lighting pass
		///
		/// @param func Function for the subpasses
		///
		[[nodiscard]]
		std::expected<void, Error> run(
			const vk::raii::CommandBuffer& command_buffer,
			graphics::RenderRuntime& resource,
			glm::u32vec2 extent,
			const std::function<std::expected<void, Error>(const vk::raii::CommandBuffer&)>& func
		) const noexcept;

	  private:

		graphics::RenderImageViewHandle luminance;
		graphics::RenderPassHandle id;

		explicit LightingPass(graphics::RenderPassHandle id, graphics::RenderImageViewHandle luminance) :
			luminance(luminance),
			id(id)
		{}

	  public:

		LightingPass(const LightingPass&) = default;
		LightingPass(LightingPass&&) = default;
		LightingPass& operator=(const LightingPass&) = default;
		LightingPass& operator=(LightingPass&&) = default;
	};
}
