module render.pass.lighting;

namespace render
{
	std::expected<LightingPass, Error> LightingPass::create(
		const graphics::Context& context,
		graphics::RenderPlan& plan,
		const LuminanceResource& luminance,
		const std::span<const graphics::RenderImageViewUsage>& usages
	) noexcept
	{
		std::vector desc = {
			luminance.attachment.use({
				.stage = vk::PipelineStageFlagBits2::eColorAttachmentOutput,
				.access =
					vk::AccessFlagBits2::eColorAttachmentRead | vk::AccessFlagBits2::eColorAttachmentWrite,
				.layout = vk::ImageLayout::eColorAttachmentOptimal,
				.usage = vk::ImageUsageFlagBits::eColorAttachment,
			}),
		};

		desc.append_range(usages);

		const auto pass_result = plan.add_pass(context, {.name = "Lighting", .usages = desc});
		if (!pass_result) return pass_result.error().forward("Create lighting pass failed");

		return LightingPass(*pass_result, luminance.attachment.view);
	}

	std::expected<void, Error> LightingPass::run(
		const vk::raii::CommandBuffer& command_buffer,
		graphics::RenderRuntime& resource,
		glm::u32vec2 extent,
		const std::function<std::expected<void, Error>(const vk::raii::CommandBuffer&)>& func
	) const noexcept
	{
		if (const auto result = resource.begin_pass(command_buffer, id); !result)
			return result.error().forward("Begin final pass failed");

		const auto attachment_info = vk::RenderingAttachmentInfo{
			.imageView = resource[luminance],
			.imageLayout = vk::ImageLayout::eColorAttachmentOptimal,
			.loadOp = vk::AttachmentLoadOp::eLoad,
			.storeOp = vk::AttachmentStoreOp::eStore,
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
