///
/// @brief Manages drawcall data from host
///
export module render.pass.resource.host_drawcall;

import common;
import glm;
import graphics;
import graphics.container.staged_buffer;
import render.pass.interface;
import render.util.per_render_state;
import std;
import vulkan;

export namespace render
{
	///
	/// @brief Resources for storing drawcalls uploaded by host
	///
	class HostDrawcallResource
	{
	  public:

		HostDrawcallResource() = default;

		///
		/// @brief Update the resource with new data without actually uploading to GPU
		///
		/// @param primitive_drawcalls List of primitive drawcalls
		/// @param transforms List of per-node transforms
		///
		[[nodiscard]]
		std::expected<void, Error> update(
			const graphics::Context& context,
			PerRenderState<std::span<const PrimitiveDrawcall>> primitive_drawcalls,
			std::span<const glm::mat4> transforms
		) noexcept;

		///
		/// @brief Upload to GPU
		///
		/// @return Array of memory barriers for the buffers
		///
		[[nodiscard]]
		std::array<vk::BufferMemoryBarrier2, 5> upload(
			const vk::raii::CommandBuffer& command_buffer
		) const noexcept;

		struct Ref
		{
			// Transform matrices buffer
			graphics::ArrayBufferRef<glm::mat4> transform;

			// Primitive drawcall buffers
			PerRenderState<graphics::ArrayBufferRef<PrimitiveDrawcall>> primitive_drawcalls;

			const Ref* operator->() const noexcept { return this; }
		};

		Ref operator->() const noexcept
		{
			return Ref{
				.transform = transform_buffer,
				.primitive_drawcalls =
					primitive_drawcall_buffers.to<graphics::ArrayBufferRef<PrimitiveDrawcall>>(),
			};
		}

	  private:

		graphics::DynArrayStagedBuffer<glm::mat4> transform_buffer =
			graphics::DynArrayStagedBuffer<glm::mat4>(
				vk::BufferUsageFlagBits::eStorageBuffer | vk::BufferUsageFlagBits::eTransferDst
			);

		PerRenderState<graphics::DynArrayStagedBuffer<PrimitiveDrawcall>> primitive_drawcall_buffers =
			PerRenderState<graphics::DynArrayStagedBuffer<PrimitiveDrawcall>>::from_args(
				vk::BufferUsageFlagBits::eStorageBuffer | vk::BufferUsageFlagBits::eTransferDst
			);

	  public:

		HostDrawcallResource(const HostDrawcallResource&) = delete;
		HostDrawcallResource(HostDrawcallResource&&) = default;
		HostDrawcallResource& operator=(const HostDrawcallResource&) = delete;
		HostDrawcallResource& operator=(HostDrawcallResource&&) = default;
	};
}
