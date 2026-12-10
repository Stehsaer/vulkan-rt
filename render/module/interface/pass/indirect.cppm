///
/// @brief GPU Indirect Pass
///
/// @details
/// Cull objects and generate drawcalls for gbuffer stage. Currently only frustum culling is supported.
///
/// Usage:
///
/// 1. Upload sorted raw drawcalls to `HostDrawcallResource`
/// 2. Call the pass to cull and generate drawcalls
/// 3. Pass the generated drawcalls (`IndirectResource`) to gbuffer pass
///
export module render.pass.indirect;

import common;
import graphics;
import graphics.container.dyn_buffer;
import render.model;
import render.pass.interface;
import render.pass.resource.host_drawcall;
import render.util.per_render_state;
import std;
import std.compat;
import vulkan;

namespace render
{
	///
	/// @brief Indirect drawcall resource
	///
	export class IndirectResource
	{
	  public:

		IndirectResource() = default;

		///
		/// @brief Resize the resource buffer
		///
		/// @param drawcall_counts Element count of drawcalls
		///
		[[nodiscard]]
		std::expected<void, Error> resize(
			const graphics::Context& context,
			render::PerRenderState<size_t> drawcall_counts
		) noexcept;

		///
		/// @brief Get references to the buffer
		///
		[[nodiscard]]
		PerRenderState<graphics::ArrayBufferRef<IndirectDrawcall>> ref() const noexcept
		{
			return indirect_drawcall_buffers.to<graphics::ArrayBufferRef<IndirectDrawcall>>();
		}

		operator PerRenderState<graphics::ArrayBufferRef<IndirectDrawcall>>() const noexcept { return ref(); }

	  private:

		PerRenderState<graphics::DynArrayBuffer<IndirectDrawcall>> indirect_drawcall_buffers =
			PerRenderState<graphics::DynArrayBuffer<IndirectDrawcall>>::from_args(
				vk::BufferUsageFlagBits::eIndirectBuffer | vk::BufferUsageFlagBits::eStorageBuffer,
				graphics::MemoryUsage::GpuOnly
			);

	  public:

		IndirectResource(const IndirectResource&) = delete;
		IndirectResource(IndirectResource&&) = default;
		IndirectResource& operator=(const IndirectResource&) = delete;
		IndirectResource& operator=(IndirectResource&&) = default;
	};

	///
	/// @brief Indirect pipeline, computes the indirect drawcalls
	///
	export class IndirectPipeline
	{
	  public:

		///
		/// @brief Create an indirect pipeline
		///
		[[nodiscard]]
		static std::expected<IndirectPipeline, Error> create(const graphics::Context& context) noexcept;

		///
		/// @brief Create a number of bindings
		///
		[[nodiscard]]
		std::expected<std::vector<class IndirectPipelineBinding>, Error> create_bindings(
			const graphics::Context& context,
			uint32_t count
		) const noexcept;

		///
		/// @brief Execute the compute pass to generate indirect drawcalls
		///
		void compute(
			const vk::raii::CommandBuffer& command_buffer,
			const class IndirectPipelineBinding& binding
		) const noexcept;

	  private:

		using PushConstant = uint32_t;
		static constexpr uint32_t WORKGROUP_SIZE = 64;

		vk::raii::DescriptorSetLayout descriptor_set_layout;
		vk::raii::PipelineLayout pipeline_layout;
		vk::raii::Pipeline pipeline;

		explicit IndirectPipeline(
			vk::raii::DescriptorSetLayout descriptor_set_layout,
			vk::raii::PipelineLayout pipeline_layout,
			vk::raii::Pipeline pipeline
		) :
			descriptor_set_layout(std::move(descriptor_set_layout)),
			pipeline_layout(std::move(pipeline_layout)),
			pipeline(std::move(pipeline))
		{}

	  public:

		IndirectPipeline(const IndirectPipeline&) = delete;
		IndirectPipeline(IndirectPipeline&&) = default;
		IndirectPipeline& operator=(const IndirectPipeline&) = delete;
		IndirectPipeline& operator=(IndirectPipeline&&) = default;
	};

	///
	/// @brief Resource set for indirect pipeline
	///
	export class IndirectPipelineBinding
	{
	  public:

		///
		/// @brief Bind indirect resources
		///
		void bind(
			const graphics::Context& context,
			const Model& model,
			graphics::ElementBufferRef<Camera> camera,
			const HostDrawcallResource& drawcall_resource,
			const IndirectResource& indirect_resource
		) noexcept;

	  private:

		std::shared_ptr<vk::raii::DescriptorPool> descriptor_pool;
		PerRenderState<vk::raii::DescriptorSet> descriptor_sets;

		std::optional<PerRenderState<graphics::ArrayBufferRef<IndirectDrawcall>>> indirect_buffers =
			std::nullopt;

		friend class IndirectPipeline;

		explicit IndirectPipelineBinding(
			std::shared_ptr<vk::raii::DescriptorPool> descriptor_pool,
			PerRenderState<vk::raii::DescriptorSet> descriptor_sets
		) noexcept :
			descriptor_pool(std::move(descriptor_pool)),
			descriptor_sets(std::move(descriptor_sets))
		{}

	  public:

		IndirectPipelineBinding(const IndirectPipelineBinding&) = delete;
		IndirectPipelineBinding(IndirectPipelineBinding&&) = default;
		IndirectPipelineBinding& operator=(const IndirectPipelineBinding&) = delete;
		IndirectPipelineBinding& operator=(IndirectPipelineBinding&& other) noexcept
		{
			// `descriptor_sets` are allocated from `descriptor_pool`; destroy before moving
			if (this != &other)
			{
				this->~IndirectPipelineBinding();
				std::construct_at(this, std::move(other));
			}
			return *this;
		}
	};
}
