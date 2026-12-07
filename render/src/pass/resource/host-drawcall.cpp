module render.pass.resource.host_drawcall;

import util.array;

namespace render
{
	std::expected<void, Error> HostDrawcallResource::update(
		const graphics::Context& context,
		PerRenderState<std::span<const PrimitiveDrawcall>> primitive_drawcalls,
		std::span<const glm::mat4> transforms
	) noexcept
	{
		if (const auto result = transform_buffer.update(context, transforms); !result)
			return result.error().forward("Update transform buffer failed");

		for (
			const auto& [data, buffer] :
			std::views::zip(primitive_drawcalls.all(), primitive_drawcall_buffers.all())
		)
		{
			if (const auto result = buffer.update(context, data); !result)
				return result.error().forward("Update primitive drawcall buffer failed");
		}

		return {};
	}

	std::array<vk::BufferMemoryBarrier2, 5> HostDrawcallResource::upload(
		const vk::raii::CommandBuffer& command_buffer
	) const noexcept
	{
		const auto transform_barrier = transform_buffer.upload(
			command_buffer,
			vk::PipelineStageFlagBits2::eVertexShader | vk::PipelineStageFlagBits2::eComputeShader
		);

		const auto primitive_drawcall_barriers =
			primitive_drawcall_buffers
				.map([&](const auto& buffer) {
					return buffer.upload(command_buffer, vk::PipelineStageFlagBits2::eComputeShader);
				})
				.as_array();

		return util::array_concat(transform_barrier, primitive_drawcall_barriers);
	}
}
