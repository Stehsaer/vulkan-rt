module main.graphics_context;

import main.config;
import vulkan;

std::expected<GraphicsContext, Error> GraphicsContext::create() noexcept
{
	const auto instance_property = graphics::InstanceProperty{};
	const auto instance_feature = graphics::InstanceFeature{};
	const auto window_config = graphics::WindowProperty{
		.title = "Vulkan-RT",
		.initial_size = {1280, 720},
		.resizable = true,
		.initial_fullscreen = false,
	};
	auto instance_result =
		graphics::WindowedInstance::create(instance_property, instance_feature, window_config);
	if (!instance_result) return instance_result.error().forward("Create instance context failed");
	auto instance = std::move(*instance_result);

	const auto device_option = graphics::DeviceFeature{
		.raytracing = true,
	};
	auto device_result = graphics::WindowedDevice::create(instance, device_option);
	if (!device_result) return device_result.error().forward("Create device context failed");
	auto device = std::move(*device_result);

	auto swapchain_result = graphics::SwapchainContext::create(
		instance,
		device,
		{
			.format = graphics::SwapchainFormat::LinearUnorm8,
			.vsync = false,
		}
	);
	if (!swapchain_result) return swapchain_result.error().forward("Create swapchain context failed");
	auto swapchain = std::move(*swapchain_result);

	const auto format = swapchain->surface_format.format;
	const auto pipeline_rendering_info = vk::PipelineRenderingCreateInfo().setColorAttachmentFormats(format);
	const auto render_scheme = graphics::ImGuiContext::Config::DynamicRendering{
		.rendering_info = pipeline_rendering_info,
	};
	const auto imgui_config = graphics::ImGuiContext::Config{.render_scheme = render_scheme};
	auto imgui_result = graphics::ImGuiContext::create(instance, device.get(), imgui_config);
	if (!imgui_result) return imgui_result.error().forward("Create ImGui context failed");
	auto imgui = std::move(*imgui_result);

	auto scene_render_resource_result =
		graphics::SceneRenderResource::create(device.get(), config::INFLIGHT_FRAMES);
	if (!scene_render_resource_result)
		return scene_render_resource_result.error().forward("Create renderer failed");
	auto scene_render_resource = std::move(*scene_render_resource_result);

	auto idle_barrier = graphics::IdleBarrier(device.get().device);

	return GraphicsContext{
		.instance = std::move(instance),
		.device = std::move(device),
		.swapchain = std::move(swapchain),
		.imgui = std::move(imgui),
		.scene_render_resource = std::move(scene_render_resource),
		.idle_barrier = std::move(idle_barrier),
	};
}
