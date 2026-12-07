module;

#include <SDL3/SDL_events.h>

module graphics.platform.windowed;

namespace graphics
{
	std::expected<SceneRenderResource::FrameResource, Error> SceneRenderResource::FrameResource::create(
		const Context& context,
		vk::raii::CommandBuffer command_buffer
	) noexcept
	{
		auto image_available = context.device.createSemaphore({});
		auto draw_fence = context.device.createFence({.flags = vk::FenceCreateFlagBits::eSignaled});

		if (!image_available) return Error::from(image_available.error());
		if (!draw_fence) return Error::from(draw_fence.error());

		return FrameResource{
			.image_available = std::move(*image_available),
			.draw_fence = std::move(*draw_fence),
			.command_buffer = std::move(command_buffer),
		};
	}

	std::expected<SceneRenderResource, Error> SceneRenderResource::create(
		const graphics::Context& context,
		uint32_t frame_inflight,
		SceneRenderOption option
	) noexcept
	{
		auto command_pool_result = context.device.createCommandPool({
			.flags = vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
			.queueFamilyIndex = context.queue.family,
		});
		if (!command_pool_result) return Error::from(command_pool_result.error());

		auto command_buffer_result = context.device.allocateCommandBuffers({
			.commandPool = *command_pool_result,
			.level = vk::CommandBufferLevel::ePrimary,
			.commandBufferCount = frame_inflight,
		});
		if (!command_buffer_result) return Error::from(command_buffer_result.error());

		auto per_frame_result = *command_buffer_result
			| std::views::as_rvalue
			| std::views::transform([&context](vk::raii::CommandBuffer command_buffer) {
				  return FrameResource::create(context, std::move(command_buffer));
			  })
			| Error::collect();

		if (!per_frame_result) return per_frame_result.error();

		return SceneRenderResource(
			option,
			std::move(*command_pool_result),
			std::move(*per_frame_result) | util::Cycle<FrameResource>::into
		);
	}

	std::expected<void, Error> Scene::render(
		const WindowedInstance& instance,
		const WindowedDevice& device,
		SwapchainContext& swapchain,
		SceneRenderResource& resource
	) noexcept
	{
		// Rebuild semaphores
		if (resource.render_complete_semaphores.size() != swapchain->image_count) [[unlikely]]
		{
			if (const auto result = device->waitIdle(); !result) return Error::from(result.error());

			auto render_complete_semaphores_result =
				std::views::iota(0_u32, swapchain->image_count)
				| std::views::transform([&device](auto) {
					  return device->createSemaphore({}).transform_error([](vk::Result result) {
						  return Error::from(result);
					  });
				  })
				| Error::collect();

			if (!render_complete_semaphores_result)
				return render_complete_semaphores_result.error().forward("Create semaphores failed");

			resource.render_complete_semaphores = std::move(*render_complete_semaphores_result);
		}

		// Handle events
		{
			SDL_Event event;
			while (SDL_PollEvent(&event)) on_event(event);
		}

		/* Acquire frames */

		resource.frame_resource.cycle();
		const auto& curr = resource.frame_resource.current();

		if (const auto result =
				device->waitForFences({*curr.draw_fence}, vk::True, resource.option.fence_timeout_ms * 1e6);
			result != vk::Result::eSuccess)
			return Error("Draw fence timed out");

		auto acquire_result = swapchain.acquire_next(
			instance,
			device,
			curr.image_available,
			std::nullopt,
			resource.option.acquire_timeout_ms * 1e6
		);
		if (!acquire_result) return acquire_result.error().forward("Acquire next frame failed");
		if (!acquire_result->has_value()) return {};

		const auto frame = **acquire_result;

		/* Run Scene */

		if (frame.extent_changed || should_force_refresh())
			if (const auto result = on_refresh(device.get(), frame.attachment.format, frame.extent); !result)
				return result.error().forward("Scene fails when handling extent change");

		if (const auto result = on_logic(device.get(), frame.extent); !result)
			return result.error().forward("Scene fails in logic");

		if (const auto result = on_prepare(device.get(), frame.extent); !result)
			return result.error().forward("Scene fails when preparing");

		if (const auto result = curr.command_buffer.begin({}); !result) return Error::from(result);
		if (const auto result = on_render(curr.command_buffer, frame.extent, frame.attachment); !result)
			return result.error().forward("Scene fails when rendering");
		if (const auto result = curr.command_buffer.end(); !result) return Error::from(result);

		/* Submit Command Buffer */

		const auto command_buffer_submit_info = vk::CommandBufferSubmitInfo{
			.commandBuffer = curr.command_buffer,
		};

		const auto wait_semaphore_info = vk::SemaphoreSubmitInfo{
			.semaphore = curr.image_available,
			.stageMask = vk::PipelineStageFlagBits2::eColorAttachmentOutput,
		};

		const auto signal_semaphore_info = vk::SemaphoreSubmitInfo{
			.semaphore = resource.render_complete_semaphores[frame.index],
		};

		const auto submit_info =
			vk::SubmitInfo2()
				.setCommandBufferInfos(command_buffer_submit_info)
				.setWaitSemaphoreInfos(wait_semaphore_info)
				.setSignalSemaphoreInfos(signal_semaphore_info);

		if (const auto result = device->resetFences(*curr.draw_fence); !result) return Error::from(result);

		{
			const auto _ = std::scoped_lock(device.get().submit_mutex);
			if (const auto result = device.get().queue.submit2(submit_info, curr.draw_fence); !result)
				return Error::from(result);

			const auto present_result =
				swapchain.present(device, frame, resource.render_complete_semaphores[frame.index]);
			if (!present_result) return present_result.error().forward("Present frame failed");
		}

		return {};
	}
}
