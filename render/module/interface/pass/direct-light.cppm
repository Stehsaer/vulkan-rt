///
/// @brief Performs primary direct lighting (PBR material)
///
/// @details Uses gbuffer and shadow visibility to determine lighting.
///
/// @note Designed to run in a dynamic rendering session. The result is directly added to the HDR output
///
/// @note The PBR doesn't take the primary light angle into account
///
export module render.pass.direct_light;

import common;
import glm;
import graphics;
import graphics.render_sched;
import render.pass.gbuffer;
import render.pass.interface;
import std;
import std.compat;
import vulkan;

namespace render
{
	///
	/// @brief Pass for direct lighting
	///
	export struct DirectLightingPass
	{
		glm::u32vec2 extent;
		graphics::RenderImageViewHandle albedo, normal, geom_normal, pbr, depth;
		graphics::RenderImageViewHandle shadow;

		///
		/// @brief Get view usage for dynamic rendering session
		///
		[[nodiscard]]
		std::vector<graphics::RenderImageViewUsage> get_pass_desc() const noexcept;

		///
		/// @param shadow Shadow visibility image handle
		///
		explicit DirectLightingPass(const GbufferResource& gbuffer, graphics::RenderImageViewHandle shadow) :
			extent(gbuffer.extent),
			albedo(gbuffer.albedo.view),
			normal(gbuffer.normal.view),
			geom_normal(gbuffer.geom_normal.view),
			pbr(gbuffer.pbr.view),
			depth(gbuffer.depth.view),
			shadow(shadow)
		{}

		DirectLightingPass(const DirectLightingPass&) = default;
		DirectLightingPass(DirectLightingPass&&) = default;
		DirectLightingPass& operator=(const DirectLightingPass&) = default;
		DirectLightingPass& operator=(DirectLightingPass&&) = default;
	};

	///
	/// @brief Direct-light pipeline
	///
	export class DirectLightingPipeline
	{
	  public:

		///
		/// @brief Create a direct lighting pipeline
		///
		[[nodiscard]]
		static std::expected<DirectLightingPipeline, Error> create(const graphics::Context& context) noexcept;

		///
		/// @brief Create a given number of bindings
		///
		[[nodiscard]]
		std::expected<std::vector<class DirectLightingPipelineBinding>, Error> create_bindings(
			const graphics::Context& context,
			uint32_t count
		) const noexcept;

		///
		/// @brief Perform lighting
		///
		[[nodiscard]]
		std::expected<void, Error> render(
			const vk::raii::CommandBuffer& command_buffer,
			const class DirectLightingPipelineBinding& binding
		) const noexcept;

	  private:

		vk::raii::DescriptorSetLayout descriptor_set_layout;
		vk::raii::PipelineLayout pipeline_layout;
		vk::raii::Pipeline pipeline;
		vk::raii::Sampler sampler;
		vk::raii::Sampler shadow_sampler;

		explicit DirectLightingPipeline(
			vk::raii::DescriptorSetLayout descriptor_set_layout,
			vk::raii::PipelineLayout pipeline_layout,
			vk::raii::Pipeline pipeline,
			vk::raii::Sampler sampler,
			vk::raii::Sampler shadow_sampler
		) :
			descriptor_set_layout(std::move(descriptor_set_layout)),
			pipeline_layout(std::move(pipeline_layout)),
			pipeline(std::move(pipeline)),
			sampler(std::move(sampler)),
			shadow_sampler(std::move(shadow_sampler))
		{}

		friend class DirectLightingPipelineBinding;

	  public:

		DirectLightingPipeline(const DirectLightingPipeline&) = delete;
		DirectLightingPipeline(DirectLightingPipeline&&) = default;
		DirectLightingPipeline& operator=(const DirectLightingPipeline&) = delete;
		DirectLightingPipeline& operator=(DirectLightingPipeline&&) = default;
	};

	///
	/// @brief Binding for direct lighting pipeline
	///
	export class DirectLightingPipelineBinding
	{
	  public:

		///
		/// @brief Bind resource and passes to the binding
		///
		void bind(
			const graphics::Context& context,
			const graphics::RenderRuntime& resource,
			const DirectLightingPass& pass,
			graphics::ElementBufferRef<Camera> camera,
			graphics::ElementBufferRef<DirectLight> direct_light
		) noexcept;

	  private:

		std::shared_ptr<vk::raii::DescriptorPool> pool;
		vk::raii::DescriptorSet set;

		vk::Sampler sampler;
		vk::Sampler shadow_sampler;

		std::optional<glm::u32vec2> extent = std::nullopt;

		[[nodiscard]]
		bool has_value() const noexcept
		{
			return extent.has_value();
		}

		explicit DirectLightingPipelineBinding(
			std::shared_ptr<vk::raii::DescriptorPool> pool,
			vk::raii::DescriptorSet set,
			vk::Sampler sampler,
			vk::Sampler shadow_sampler
		) :
			pool(std::move(pool)),
			set(std::move(set)),
			sampler(sampler),
			shadow_sampler(shadow_sampler)
		{}

		friend class DirectLightingPipeline;

	  public:

		DirectLightingPipelineBinding(const DirectLightingPipelineBinding&) = delete;
		DirectLightingPipelineBinding(DirectLightingPipelineBinding&&) = default;
		DirectLightingPipelineBinding& operator=(const DirectLightingPipelineBinding&) = delete;
		DirectLightingPipelineBinding& operator=(DirectLightingPipelineBinding&& other) noexcept
		{
			// `set` is allocated from `pool`; destroy before moving
			if (this != &other)
			{
				this->~DirectLightingPipelineBinding();
				std::construct_at(this, std::move(other));
			}
			return *this;
		}
	};
}
