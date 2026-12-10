module;

#include <SDL3/SDL_events.h>

///
/// @brief Primary render page that runs the scene rendering
///
export module main.page.render;

import common;
import common.page;
import container.cycle;
import glm;
import graphics;
import graphics.idle_barrier;
import graphics.platform.windowed;
import main.argument;
import main.aux_resource;
import main.drawcall_gen;
import main.graphics_context;
import main.gui_scene;
import main.param;
import main.ui.perf_window;
import main.ui.sched_visualize;
import model.gltf;
import render.model;
import render.pass;
import render.pass.resource.raytrace;
import std;
import std.compat;
import vulkan;

namespace page
{
	///
	/// @brief Primary render page that runs the scene rendering
	///
	export class RenderPage : public graphics::Scene, public Page
	{
	  public:

		[[nodiscard]]
		std::expected<std::unique_ptr<Page>, Error> run() noexcept override;

		///
		/// @brief Creates a render page by providing model and TLAS
		///
		[[nodiscard]]
		static std::expected<RenderPage, Error> create(
			std::shared_ptr<GraphicsContext> context,
			render::Model model,
			render::Tlas tlas
		) noexcept;

	  private:

		/* GPU Resource */

		std::shared_ptr<GraphicsContext> context;

		render::StaticResource static_resource;
		render::Model model;
		render::Tlas tlas;
		render::RaytraceResource raytrace_resource;
		AuxResource aux_resource;

		render::Pipeline pipeline;
		util::Cycle<render::PipelineBinding> binding;

		std::optional<render::Runtime> runtime = std::nullopt;

		graphics::IdleBarrier idle;

		/* CPU Scene */

		DrawcallGenerator drawcall_generator;
		Param param = {};

		/* UI */

		std::optional<GpuPerfWindow> perf_window;
		std::optional<ScheduleVisualizer> visualizer;

		/* Page Status */

		size_t frame_counter = 0;
		bool quit_signaled = false;

		/* Constructor */

		explicit RenderPage(
			std::shared_ptr<GraphicsContext> context,
			render::StaticResource static_resource,
			render::Model model,
			render::Tlas tlas,
			render::RaytraceResource raytrace_resource,
			AuxResource aux_resource,
			render::Pipeline pipeline,
			util::Cycle<render::PipelineBinding> binding
		) :
			context(std::move(context)),
			static_resource(std::move(static_resource)),
			model(std::move(model)),
			tlas(std::move(tlas)),
			raytrace_resource(std::move(raytrace_resource)),
			aux_resource(std::move(aux_resource)),
			pipeline(std::move(pipeline)),
			binding(std::move(binding)),
			idle(this->context->device.get().device)
		{}

		/* Private Impl */

		void on_gui(glm::u32vec2 extent) noexcept;

		/* Scene Interface */

		bool should_force_refresh() noexcept override;

		void on_event(const SDL_Event& event) noexcept override;

		std::expected<void, Error> on_refresh(
			const graphics::Context& context,
			vk::Format swapchain_format,
			glm::u32vec2 swapchain_extent
		) noexcept override;

		std::expected<void, Error> on_logic(
			const graphics::Context& context,
			glm::u32vec2 extent
		) noexcept override;

		std::expected<void, Error> on_prepare(
			const graphics::Context& context,
			glm::u32vec2 extent
		) noexcept override;

		std::expected<void, Error> on_render(
			const vk::raii::CommandBuffer& command_buffer,
			glm::u32vec2 extent,
			graphics::AttachmentView swapchain
		) noexcept override;

	  public:

		RenderPage(const RenderPage&) = delete;
		RenderPage(RenderPage&&) = default;
		RenderPage& operator=(const RenderPage&) = delete;

		RenderPage& operator=(RenderPage&& other) noexcept
		{
			// Vulkan members depend on the device owned by `context`; `idle` holds its raw handle
			if (this != &other)
			{
				this->~RenderPage();
				std::construct_at(this, std::move(other));
			}
			return *this;
		}
	};
}
