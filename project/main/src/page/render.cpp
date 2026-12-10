module;

#include <SDL3/SDL_events.h>
#include <imgui.h>

module main.page.render;

import main.config;
import main.ui.sched_visualize;
import render.pass.interface;

namespace page
{
	std::expected<std::unique_ptr<Page>, Error> RenderPage::run() noexcept
	{
		while (!quit_signaled)
		{
			if (const auto result = render(
					context->instance,
					context->device,
					context->swapchain,
					context->scene_render_resource
				);
				!result)
				return result.error().forward("Render page failed");
		}

		return nullptr;
	}

	std::expected<RenderPage, Error> RenderPage::create(
		std::shared_ptr<GraphicsContext> context,
		render::Model model,
		render::Tlas tlas
	) noexcept
	{
		auto static_resource_result =
			render::StaticResource::create(context->device.get(), config::INFLIGHT_FRAMES);
		if (!static_resource_result)
			return static_resource_result.error().forward("Create static resource failed");
		auto static_resource = std::move(*static_resource_result);

		auto raytrace_resource_result =
			render::RaytraceResource::create(context->device.get(), static_resource.raytrace_layout, model);
		if (!raytrace_resource_result)
			return raytrace_resource_result.error().forward("Create raytrace resource failed");
		auto raytrace_resource = std::move(*raytrace_resource_result);

		auto pipeline_result = render::Pipeline::create(
			context->device.get(),
			static_resource,
			context->swapchain->surface_format.format
		);
		if (!pipeline_result) return pipeline_result.error().forward("Create pipeline failed");
		auto pipeline = std::move(*pipeline_result);

		auto binding_result = pipeline.create_bindings(context->device.get(), config::INFLIGHT_FRAMES);
		if (!binding_result) return binding_result.error().forward("Create pipeline binding failed");
		auto binding = std::move(*binding_result) | util::Cycle<render::PipelineBinding>::into;

		auto aux_resource_result = AuxResource::create(context->device.get());
		if (!aux_resource_result)
			return aux_resource_result.error().forward("Create auxiliary resource failed");
		auto aux_resource = std::move(*aux_resource_result);

		return RenderPage(
			std::move(context),
			std::move(static_resource),
			std::move(model),
			std::move(tlas),
			std::move(raytrace_resource),
			std::move(aux_resource),
			std::move(pipeline),
			std::move(binding)
		);
	}

	bool RenderPage::should_force_refresh() noexcept
	{
		return !runtime.has_value();
	}

	std::expected<void, Error> RenderPage::on_refresh(
		const graphics::Context& context,
		vk::Format swapchain_format,
		glm::u32vec2 swapchain_extent
	) noexcept
	{
		runtime.reset();
		visualizer.reset();

		auto runtime_result =
			render::Runtime::create(context, swapchain_extent, config::INFLIGHT_FRAMES, swapchain_format);
		if (!runtime_result) return runtime_result.error().forward("Create runtime failed");
		runtime = std::move(*runtime_result);

		visualizer = ScheduleVisualizer(runtime->runtime.get_schedule());
		perf_window = GpuPerfWindow(
			runtime->runtime.get_schedule(),
			context.phy_device.getProperties().limits.timestampPeriod
		);

		return {};
	}

	void RenderPage::on_event(const SDL_Event& event) noexcept
	{
		if (event.type == SDL_EVENT_QUIT) quit_signaled = true;
		context->imgui.process_event(event);
	}

	std::expected<void, Error> RenderPage::on_logic(
		const graphics::Context& context [[maybe_unused]],
		glm::u32vec2 extent
	) noexcept
	{
		if (const auto result = this->context->imgui.new_frame(); !result)
			return result.error().forward("Begin new frame for ImGui failed");

		if (const auto result = perf_window->update(runtime->runtime); !result)
			return result.error().forward("Update GPU performance failed");

		on_gui(extent);

		if (const auto result = this->context->imgui.render(); !result)
			return result.error().forward("Render ImGui failed");

		frame_counter++;

		return {};
	}

	std::expected<void, Error> RenderPage::on_prepare(
		const graphics::Context& context,
		glm::u32vec2 extent [[maybe_unused]]
	) noexcept
	{
		if (!runtime) return Error("Empty runtime");

		binding.cycle();
		static_resource.cycle();

		auto [drawcalls, transforms] = drawcall_generator.compute(model, glm::mat4(1.0f));
		const auto camera = param.camera.get_and_update(extent);
		const auto primary_light = param.primary_light.get();
		const auto exposure_param = param.exposure.get(ImGui::GetIO().DeltaTime, extent);

		const auto update_result = static_resource.update(
			context,
			drawcalls.to<std::span<const render::PrimitiveDrawcall>>(),
			transforms,
			camera,
			exposure_param,
			primary_light
		);
		if (!update_result) return update_result.error().forward("Update static resource failed");

		binding.current().bind(
			context,
			static_resource,
			model,
			tlas,
			raytrace_resource,
			*runtime,
			aux_resource.exposure_mask_view,
			aux_resource.stbn_noise.view,
			frame_counter
		);

		return {};
	}

	std::expected<void, Error> RenderPage::on_render(
		const vk::raii::CommandBuffer& command_buffer,
		glm::u32vec2 extent [[maybe_unused]],
		graphics::AttachmentView swapchain
	) noexcept
	{
		if (!runtime) return Error("Empty runtime");

		static_resource.upload(command_buffer);

		const auto run_result = runtime->run(
			command_buffer,
			pipeline,
			binding.current(),
			swapchain,
			[this](const vk::raii::CommandBuffer& command_buffer) -> std::expected<void, Error> {
				return context->imgui.draw(command_buffer);
			}
		);
		if (!run_result) return run_result.error().forward("Run failed");

		return {};
	}

	void RenderPage::on_gui(glm::u32vec2 extent) noexcept
	{
		auto& io = ImGui::GetIO();

		auto& drawlist = *ImGui::GetBackgroundDrawList();
		const auto fps_text = std::format("{:.1f} FPS", io.Framerate);

		drawlist.AddText({12, 12}, IM_COL32(0, 0, 0, 255), fps_text.c_str());
		drawlist.AddText({10, 10}, IM_COL32(255, 255, 255, 255), fps_text.c_str());

		param.ui(extent);
		visualizer->visualize(runtime->runtime.get_schedule());
		perf_window->display(runtime->runtime.get_schedule());

		ImGui::ShowDemoWindow();
	}
}
