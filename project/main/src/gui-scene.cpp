module;

#include <SDL3/SDL_events.h>

module main.gui_scene;

std::expected<void, Error> GuiOnlyScene::on_refresh(
	const graphics::Context& context,
	vk::Format format,
	glm::u32vec2 extent [[maybe_unused]]
) noexcept
{
	runtime.reset();

	graphics::RenderPlan plan;

	const auto swapchain_desc = graphics::RenderExternalImageDescription{
		.format = format,
		.pre = graphics::RenderImageAccess::undefined,
		.post = {
				 .stage = vk::PipelineStageFlagBits2::eBottomOfPipe,
				 .access = {},
				 .layout = vk::ImageLayout::ePresentSrcKHR,
				 },
	};

	const auto swapchain_result = plan.add_ext_attachment(context, swapchain_desc);
	if (!swapchain_result) return swapchain_result.error().forward("Register swapchain failed");
	const auto swapchain = *swapchain_result;

	const auto final_pass_result = render::FinalPass::create(context, plan, swapchain, {});
	if (!final_pass_result) return final_pass_result.error().forward("Create final pass failed");
	const auto final_pass = *final_pass_result;

	auto schedule_result = plan.compile(context);
	if (!schedule_result) return schedule_result.error().forward("Compile render plan failed");
	const auto schedule = std::move(*schedule_result);

	auto resource_result = graphics::RenderRuntime::create(context, schedule, 3);
	if (!resource_result) return resource_result.error().forward("Create resources failed");

	runtime = RenderRuntime{
		.resource = std::move(*resource_result),
		.swapchain = swapchain,
		.pass = final_pass,
	};

	return {};
}

bool GuiOnlyScene::should_force_refresh() noexcept
{
	return !runtime.has_value();
}

void GuiOnlyScene::on_event(const SDL_Event& event) noexcept
{
	if (event.type == SDL_EVENT_QUIT) quit_signaled = true;
	get_imgui_context().process_event(event);
}

std::expected<void, Error> GuiOnlyScene::on_logic(
	const graphics::Context& context [[maybe_unused]],
	glm::u32vec2 extent [[maybe_unused]]
) noexcept
{
	auto& imgui = get_imgui_context();

	if (const auto result = imgui.new_frame(); !result)
		return result.error().forward("Begin new frame for ImGui failed");

	const auto result = on_gui(quit_signaled);

	if (const auto result = imgui.render(); !result) return result.error().forward("Render ImGui failed");

	return result;
}

std::expected<void, Error> GuiOnlyScene::on_prepare(
	const graphics::Context& context [[maybe_unused]],
	glm::u32vec2 extent [[maybe_unused]]
) noexcept
{
	// NO IMPL
	return {};
}

std::expected<void, Error> GuiOnlyScene::on_render(
	const vk::raii::CommandBuffer& command_buffer,
	glm::u32vec2 extent,
	graphics::AttachmentView swapchain
) noexcept
{
	if (!runtime.has_value()) return Error("Runtime is empty");

	if (const auto result = runtime->resource.link_external(runtime->swapchain.image, swapchain); !result)
		return result.error().forward("Link swapchain failed");

	if (const auto result = runtime->resource.begin_render(command_buffer, false); !result)
		return result.error().forward("Start render failed");

	if (const auto result = runtime->pass.run(
			command_buffer,
			runtime->resource,
			extent,
			[this](const auto& command_buffer) { return get_imgui_context().draw(command_buffer); }
		);
		!result)
		return result.error().forward("Run final pass failed");

	if (const auto result = runtime->resource.finalize_render(command_buffer); !result)
		return result.error().forward("Finalize render failed");

	if (const auto result = runtime->resource.cycle(); !result)
		return result.error().forward("Cycle resource failed");

	return {};
}
