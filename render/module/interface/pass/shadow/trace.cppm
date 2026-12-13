export module render.pass.shadow:trace;

import :resource;
import common;
import glm;
import graphics;
import graphics.noise_3d;
import graphics.render_sched;
import graphics.triv_descriptor_set;
import render.model;
import render.pass.downsample;
import render.pass.interface;
import render.pass.resource.raytrace;
import std;
import std.compat;
import vulkan;

namespace render::shadow
{
	///
	/// @brief Pass for initial tracing
	///
	struct TracePass
	{
		graphics::RenderPassHandle handle;

		glm::u32vec2 full_extent, half_extent;
		graphics::RenderImageViewHandle depth;
		graphics::RenderImageViewHandle output;

		///
		/// @brief Create initial tracing pass
		///
		[[nodiscard]]
		static std::expected<TracePass, Error> create(
			const graphics::Context& context,
			graphics::RenderPlan& plan,
			const ShadowResource& resource,
			const HalfGbufferResource& gbuffer
		) noexcept;
	};

	///
	/// @brief Input for initial tracing (set 1)
	///
	struct TraceInput : public graphics::trivset::LayoutBase
	{
		AccelerationStructure tlas;
		UniformBuffer direct_light;
		UniformBuffer camera;
		CombinedImageSampler depth_tex;
		CombinedImageSampler noise_tex;
		StorageImage shadow_tex;

		static constexpr auto STAGE = vk::ShaderStageFlagBits::eRaygenKHR;
		static constexpr auto SLOT_LIST = std::make_tuple(
			&TraceInput::tlas,
			&TraceInput::direct_light,
			&TraceInput::camera,
			&TraceInput::depth_tex,
			&TraceInput::noise_tex,
			&TraceInput::shadow_tex
		);
	};

	///
	/// @brief Pipeline for initial tracing
	///
	class TracePipeline
	{
	  public:

		///
		/// @brief Create a shadow raytracing pipeline
		///
		[[nodiscard]]
		static std::expected<TracePipeline, Error> create(
			const graphics::Context& context,
			const MaterialLayout& material_layout,
			const RaytraceResourceLayout& raytrace_layout
		) noexcept;

		///
		/// @brief Create bindings
		///
		[[nodiscard]]
		std::expected<std::vector<class TracePipelineBinding>, Error> create_bindings(
			const graphics::Context& context,
			uint32_t count
		) const noexcept;

		///
		/// @brief Execute raytracing
		///
		std::expected<void, Error> trace(
			const vk::raii::CommandBuffer& command_buffer,
			graphics::RenderRuntime& runtime,
			const class TracePipelineBinding& binding
		) const noexcept;

	  private:

		struct PushConstant
		{
			glm::u32vec2 full_size;
			uint32_t frame_index;
			glm::u32vec3 noise_size;
		};

		graphics::trivset::Layout<TraceInput> input_layout;
		vk::raii::PipelineLayout pipeline_layout;

		vk::raii::Pipeline pipeline;

		graphics::Buffer sbt_buffer;

		vk::StridedDeviceAddressRegionKHR raygen_region;
		vk::StridedDeviceAddressRegionKHR miss_region;
		vk::StridedDeviceAddressRegionKHR hitgroup_region;

		vk::raii::Sampler sampler;

		static std::expected<vk::raii::PipelineLayout, Error> create_pipeline_layout(
			const graphics::Context& context,
			vk::DescriptorSetLayout material_layout,
			vk::DescriptorSetLayout mesh_resource_layout,
			vk::DescriptorSetLayout input_layout
		) noexcept;

		explicit TracePipeline(
			graphics::trivset::Layout<TraceInput> input_layout,
			vk::raii::PipelineLayout pipeline_layout,
			vk::raii::Pipeline pipeline,
			graphics::Buffer sbt_buffer,
			vk::StridedDeviceAddressRegionKHR raygen_region,
			vk::StridedDeviceAddressRegionKHR miss_region,
			vk::StridedDeviceAddressRegionKHR hitgroup_region,
			vk::raii::Sampler sampler
		) :
			input_layout(std::move(input_layout)),
			pipeline_layout(std::move(pipeline_layout)),
			pipeline(std::move(pipeline)),
			sbt_buffer(std::move(sbt_buffer)),
			raygen_region(raygen_region),
			miss_region(miss_region),
			hitgroup_region(hitgroup_region),
			sampler(std::move(sampler))
		{}

	  public:

		TracePipeline(const TracePipeline&) = delete;
		TracePipeline(TracePipeline&&) = default;
		TracePipeline& operator=(const TracePipeline&) = delete;
		TracePipeline& operator=(TracePipeline&&) = default;
	};

	///
	/// @brief Binding for initial tracing pipeline
	///
	///
	class TracePipelineBinding
	{
	  public:

		///
		/// @brief Bind resources to the binding
		///
		/// @param noise_tex Dual-channel 3D noise texture, required to be 128x128x64 in size
		/// @param frame_index Frame index, increments in each frame ideally
		///
		void bind(
			const graphics::Context& context,
			const graphics::RenderRuntime& runtime,
			const MaterialList& material,
			const Tlas& tlas,
			const RaytraceResource& raytrace_res,
			const TracePass& pass,
			graphics::ElementBufferRef<Camera> camera,
			graphics::ElementBufferRef<DirectLight> direct_light,
			const graphics::Noise3D& noise_tex,
			uint32_t frame_index
		) noexcept;

	  private:

		graphics::trivset::Set<TraceInput> input_set;
		vk::Sampler sampler;

		struct Resource
		{
			graphics::RenderPassHandle pass;

			glm::u32vec2 full_extent;
			glm::u32vec2 half_extent;
			glm::u32vec3 noise_size;
			uint32_t frame_index;

			vk::DescriptorSet material_set;
			vk::DescriptorSet raytrace_res_set;
		};

		std::optional<Resource> resource = std::nullopt;

		auto operator->() const noexcept { return resource.operator->(); }

		[[nodiscard]]
		bool has_value() const noexcept
		{
			return resource.has_value();
		}

		friend TracePipeline;

		TracePipelineBinding(graphics::trivset::Set<TraceInput> input_set, vk::Sampler depth_sampler) :
			input_set(std::move(input_set)),
			sampler(depth_sampler)
		{}

	  public:

		TracePipelineBinding(const TracePipelineBinding&) = delete;
		TracePipelineBinding(TracePipelineBinding&&) = default;
		TracePipelineBinding& operator=(const TracePipelineBinding&) = delete;
		TracePipelineBinding& operator=(TracePipelineBinding&&) = default;
	};
}
