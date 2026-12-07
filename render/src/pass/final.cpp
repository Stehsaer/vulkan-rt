module render.pass.final;

namespace render
{
	std::expected<FinalPass, Error> FinalPass::create(
		const graphics::Context& context,
		graphics::RenderPlan& plan,
		graphics::RenderAttachmentHandle swapchain,
		const std::span<const graphics::RenderImageViewUsage>& usages
	) noexcept
	{
		std::vector<graphics::RenderImageViewUsage> desc = {
			swapchain.use({
				.stage = vk::PipelineStageFlagBits2::eColorAttachmentOutput,
				.access =
					vk::AccessFlagBits2::eColorAttachmentRead | vk::AccessFlagBits2::eColorAttachmentWrite,
				.layout = vk::ImageLayout::eColorAttachmentOptimal,
				.usage = vk::ImageUsageFlagBits::eColorAttachment,
			}),
		};

		desc.append_range(usages);

		const auto pass_result = plan.add_pass(context, {.name = "Final", .usages = desc});
		if (!pass_result) return pass_result.error().forward("Create final pass failed");
		return FinalPass(*pass_result, swapchain.view);
	}

	std::expected<void, Error> FinalPass::run(
		const vk::raii::CommandBuffer& command_buffer,
		graphics::RenderRuntime& resource,
		glm::u32vec2 extent,
		const std::function<std::expected<void, Error>(const vk::raii::CommandBuffer&)>& func
	) const noexcept
	{
		if (const auto result = resource.begin_pass(command_buffer, id); !result)
			return result.error().forward("Begin final pass failed");

		const auto attachment_info = vk::RenderingAttachmentInfo{
			.imageView = resource[swapchain],
			.imageLayout = vk::ImageLayout::eColorAttachmentOptimal,
			.loadOp = vk::AttachmentLoadOp::eClear,
			.storeOp = vk::AttachmentStoreOp::eStore,
			.clearValue = vk::ClearColorValue(0.0f, 0.0f, 0.0f, 0.0f),
		};

		const auto render_area = vk::Rect2D{
			.offset = {.x = 0, .y = 0},
			.extent = graphics::to<vk::Extent2D>(extent),
		};

		command_buffer.beginRendering(
			vk::RenderingInfo()
				.setColorAttachments(attachment_info)
				.setRenderArea(render_area)
				.setLayerCount(1)
		);

		if (const auto result = func(command_buffer); !result)
			return result.error().forward("Run final pass failed");

		command_buffer.endRendering();

		return {};
	}
}
