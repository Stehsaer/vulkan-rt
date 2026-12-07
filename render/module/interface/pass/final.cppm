///
/// @brief Dynamic rendering session for final output
/// @details
/// Defines a dynamic session, where its output will eventually be presented to swapchain.
///	The only attachment is the output image, mounted at location 0
///
export module render.pass.final;

import common;
import glm;
import graphics;
import graphics.render_sched;
import std;
import vulkan;

namespace render
{
	///
	/// @brief Final pass instance
	/// @details Provide a callback for `FinalPass::run` to run the pass
	///
	export class FinalPass
	{
	  public:

		///
		/// @brief Create a final pass instance
		///
		[[nodiscard]]
		static std::expected<FinalPass, Error> create(
			const graphics::Context& context,
			graphics::RenderPlan& plan,
			graphics::RenderAttachmentHandle swapchain,
			const std::span<const graphics::RenderImageViewUsage>& usages
		) noexcept;

		///
		/// @brief Run the pass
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

		graphics::RenderPassHandle id;
		graphics::RenderImageViewHandle swapchain;

		explicit FinalPass(graphics::RenderPassHandle id, graphics::RenderImageViewHandle swapchain) :
			id(id),
			swapchain(swapchain)
		{}

	  public:

		FinalPass(const FinalPass&) = default;
		FinalPass(FinalPass&&) = default;
		FinalPass& operator=(const FinalPass&) = default;
		FinalPass& operator=(FinalPass&&) = default;
	};
}
