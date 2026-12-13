module graphics.noise_3d;

import glm;
import graphics.command_runner;

namespace graphics
{
	std::expected<Noise3D, Error> Noise3D::create(
		const graphics::Context& context,
		std::span<const std::byte> data,
		glm::u32vec3 size
	) noexcept
	{
		const auto byte_per_pixel = data.size_bytes() / (size.x * size.y * size.z);

		if (byte_per_pixel * size.x * size.y * size.z != data.size_bytes()) [[unlikely]]
		{
			return Error(
				"Dimension mismatch",
				std::format("Invalid data size {} bytes with dimension {}", data.size_bytes(), size)
			);
		}

		vk::Format format;
		switch (byte_per_pixel)
		{
		case 2:
			format = vk::Format::eR8G8Snorm;
			break;

		case 4:
			format = vk::Format::eR16G16Snorm;
			break;

		[[unlikely]]
		default:
			return Error(
				"Unknown dimension",
				std::format("Can't infer format from BPP = {}", byte_per_pixel)
			);
		}

		const auto extent = graphics::to<vk::Extent3D>(size);

		/*===== Allocate =====*/

		const auto image_create_info = vk::ImageCreateInfo{
			.imageType = vk::ImageType::e3D,
			.format = format,
			.extent = extent,
			.mipLevels = 1,
			.arrayLayers = 1,
			.samples = vk::SampleCountFlagBits::e1,
			.tiling = vk::ImageTiling::eOptimal,
			.usage = vk::ImageUsageFlagBits::eSampled | vk::ImageUsageFlagBits::eTransferDst,
			.sharingMode = vk::SharingMode::eExclusive,
			.initialLayout = vk::ImageLayout::eUndefined,
		};

		const auto staging_buffer_create_info = vk::BufferCreateInfo{
			.size = data.size_bytes(),
			.usage = vk::BufferUsageFlagBits::eTransferSrc,
			.sharingMode = vk::SharingMode::eExclusive,
		};

		auto image_result = context.allocator.create_image(image_create_info, MemoryUsage::GpuOnly);
		auto staging_buffer_result =
			context.allocator.create_buffer(staging_buffer_create_info, MemoryUsage::CpuToGpu);

		if (!image_result) return image_result.error().forward("Create STBN image failed");
		if (!staging_buffer_result)
			return staging_buffer_result.error().forward("Create staging buffer failed");

		auto image = std::move(*image_result);
		auto staging_buffer = std::move(*staging_buffer_result);

		/*===== Copy =====*/

		if (const auto result = staging_buffer.upload(data); !result)
			return result.error().forward("Copy data to staging buffer failed");

		/*===== Upload =====*/

		auto runner_result = CommandRunner::create(context);
		if (!runner_result) return runner_result.error().forward("Create command runner failed");
		auto runner = std::move(*runner_result);

		const auto pre_barrier = vk::ImageMemoryBarrier2{
			.srcStageMask = vk::PipelineStageFlagBits2::eTopOfPipe,
			.srcAccessMask = {},
			.dstStageMask = vk::PipelineStageFlagBits2::eTransfer,
			.dstAccessMask = vk::AccessFlagBits2::eTransferWrite,
			.oldLayout = vk::ImageLayout::eUndefined,
			.newLayout = vk::ImageLayout::eTransferDstOptimal,
			.srcQueueFamilyIndex = vk::QueueFamilyIgnored,
			.dstQueueFamilyIndex = vk::QueueFamilyIgnored,
			.image = image,
			.subresourceRange = graphics::base_level_image_range(vk::ImageAspectFlagBits::eColor),
		};

		const auto post_barrier = vk::ImageMemoryBarrier2{
			.srcStageMask = vk::PipelineStageFlagBits2::eTransfer,
			.srcAccessMask = vk::AccessFlagBits2::eTransferWrite,
			.dstStageMask = vk::PipelineStageFlagBits2::eAllGraphics
				| vk::PipelineStageFlagBits2::eComputeShader
				| vk::PipelineStageFlagBits2::eRayTracingShaderKHR,
			.dstAccessMask = vk::AccessFlagBits2::eNone,
			.oldLayout = vk::ImageLayout::eTransferDstOptimal,
			.newLayout = vk::ImageLayout::eShaderReadOnlyOptimal,
			.srcQueueFamilyIndex = vk::QueueFamilyIgnored,
			.dstQueueFamilyIndex = vk::QueueFamilyIgnored,
			.image = image,
			.subresourceRange = graphics::base_level_image_range(vk::ImageAspectFlagBits::eColor),
		};

		const auto buffer_image_copy = vk::BufferImageCopy{
			.bufferOffset = 0,
			.bufferRowLength = 0,
			.bufferImageHeight = 0,
			.imageSubresource = graphics::base_level_image_layer(vk::ImageAspectFlagBits::eColor),
			.imageOffset = {.x = 0, .y = 0, .z = 0},
			.imageExtent = extent,
		};

		const auto run_result = runner.run(context, [&](const vk::raii::CommandBuffer& command_buffer) {
			command_buffer.pipelineBarrier2(vk::DependencyInfo().setImageMemoryBarriers(pre_barrier));
			command_buffer.copyBufferToImage(
				staging_buffer,
				image,
				vk::ImageLayout::eTransferDstOptimal,
				buffer_image_copy
			);
			command_buffer.pipelineBarrier2(vk::DependencyInfo().setImageMemoryBarriers(post_barrier));
		});
		if (!run_result) return run_result.error().forward("Run copy commands failed");

		/*===== Image View =====*/

		const auto image_view_create_info = vk::ImageViewCreateInfo{
			.image = image,
			.viewType = vk::ImageViewType::e3D,
			.format = format,
			.subresourceRange = graphics::base_level_image_range(vk::ImageAspectFlagBits::eColor),
		};
		auto image_view_result = context.device.createImageView(image_view_create_info);
		if (!image_view_result) return Error::from(image_view_result);
		auto image_view = std::move(*image_view_result);

		return Noise3D{
			.image = std::move(image),
			.view = std::move(image_view),
			.size = size,
		};
	}
}
