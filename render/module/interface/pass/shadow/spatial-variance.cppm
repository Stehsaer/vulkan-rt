export module render.pass.shadow:spatial_variance;

import :resource;
import common;
import glm;
import graphics;
import graphics.compute_pipeline;
import graphics.render_sched;
import graphics.triv_descriptor_set;
import render.pass.downsample;
import render.pass.interface;
import std;
import std.compat;
import vulkan;

namespace render::shadow
{
	///
	/// @brief Pass for spatial variance calculation
	///
	struct SpatialVariancePass
	{
		graphics::RenderPassHandle compute_pass, filter_pass;

		glm::u32vec2 full_extent, half_extent;

		graphics::RenderImageViewHandle sample;
		graphics::RenderImageViewHandle stddev;
		graphics::RenderImageViewHandle mean;
		graphics::RenderImageViewHandle filtered_stddev;
		graphics::RenderImageViewHandle depth;
		graphics::RenderImageViewHandle normal;

		///
		/// @brief Create the spatial variance pass
		///
		[[nodiscard]]
		static std::expected<SpatialVariancePass, Error> create(
			const graphics::Context& context,
			graphics::RenderPlan& plan,
			const ShadowResource& resource,
			const HalfGbufferResource& gbuffer
		) noexcept;
	};

	///
	/// @brief Input for spatial variance calculation (compute pass)
	///
	struct SpatialVarianceComputeInput : public graphics::trivset::LayoutBase
	{
		CombinedImageSampler input_tex;
		StorageImage mean_tex;
		StorageImage stddev_tex;
		CombinedImageSampler depth_tex;
		CombinedImageSampler normal_tex;
		UniformBuffer camera;

		static constexpr auto STAGE = vk::ShaderStageFlagBits::eCompute;
		static constexpr auto SLOT_LIST = std::make_tuple(
			&SpatialVarianceComputeInput::input_tex,
			&SpatialVarianceComputeInput::mean_tex,
			&SpatialVarianceComputeInput::stddev_tex,
			&SpatialVarianceComputeInput::depth_tex,
			&SpatialVarianceComputeInput::normal_tex,
			&SpatialVarianceComputeInput::camera
		);
	};

	///
	/// @brief Input for spatial variance calculation (filter pass)
	///
	struct SpatialVarianceFilterInput : public graphics::trivset::LayoutBase
	{
		CombinedImageSampler input_stddev_tex;
		StorageImage output_stddev_tex;
		CombinedImageSampler depth_tex;
		CombinedImageSampler normal_tex;
		UniformBuffer camera;

		static constexpr auto STAGE = vk::ShaderStageFlagBits::eCompute;
		static constexpr auto SLOT_LIST = std::make_tuple(
			&SpatialVarianceFilterInput::input_stddev_tex,
			&SpatialVarianceFilterInput::output_stddev_tex,
			&SpatialVarianceFilterInput::depth_tex,
			&SpatialVarianceFilterInput::normal_tex,
			&SpatialVarianceFilterInput::camera
		);
	};

	///
	/// @brief Pipeline for spatial variance calculation
	///
	class SpatialVariancePipeline
	{
	  public:

		///
		/// @brief Create spatial variance pipeline
		///
		[[nodiscard]]
		static std::expected<SpatialVariancePipeline, Error> create(
			const graphics::Context& context
		) noexcept;

		///
		/// @brief Create a given amount of bindings
		///
		[[nodiscard]]
		std::expected<std::vector<class SpatialVariancePipelineBinding>, Error> create_bindings(
			const graphics::Context& context,
			uint32_t count
		) const noexcept;

		///
		/// @brief Generate spatial variance
		///
		[[nodiscard]]
		std::expected<void, Error> generate(
			const vk::raii::CommandBuffer& command_buffer,
			graphics::RenderRuntime& runtime,
			const class SpatialVariancePipelineBinding& binding
		) const noexcept;

	  private:

		static constexpr auto BLOCK_SIZE = 16_u32;

		struct Extent
		{
			glm::u32vec2 half;
			glm::u32vec2 full;
		};

		using ComputePipeline = graphics::ComputePipeline<Extent, {16, 16, 1}>;
		using FilterPipeline = graphics::ComputePipeline<Extent, {16, 16, 1}>;

		graphics::trivset::Layout<SpatialVarianceComputeInput> compute_set_layout;
		ComputePipeline compute_pipeline;

		graphics::trivset::Layout<SpatialVarianceFilterInput> filter_set_layout;
		FilterPipeline filter_pipeline;

		vk::raii::Sampler sampler;

		explicit SpatialVariancePipeline(
			graphics::trivset::Layout<SpatialVarianceComputeInput> compute_set_layout,
			ComputePipeline compute_pipeline,
			graphics::trivset::Layout<SpatialVarianceFilterInput> filter_set_layout,
			FilterPipeline filter_pipeline,
			vk::raii::Sampler sampler
		) :
			compute_set_layout(std::move(compute_set_layout)),
			compute_pipeline(std::move(compute_pipeline)),
			filter_set_layout(std::move(filter_set_layout)),
			filter_pipeline(std::move(filter_pipeline)),
			sampler(std::move(sampler))
		{}

	  public:

		SpatialVariancePipeline(const SpatialVariancePipeline&) = delete;
		SpatialVariancePipeline(SpatialVariancePipeline&&) = default;
		SpatialVariancePipeline& operator=(const SpatialVariancePipeline&) = delete;
		SpatialVariancePipeline& operator=(SpatialVariancePipeline&&) = default;
	};

	///
	/// @brief Binding for spatial variance pipeline
	///
	class SpatialVariancePipelineBinding
	{
	  public:

		///
		/// @brief Bind resources to binding
		///
		void bind(
			const graphics::Context& context,
			const graphics::RenderRuntime& runtime,
			const SpatialVariancePass& pass,
			graphics::ElementBufferRef<Camera> camera
		) noexcept;

	  private:

		graphics::trivset::Set<SpatialVarianceComputeInput> compute_set;
		graphics::trivset::Set<SpatialVarianceFilterInput> filter_set;
		vk::Sampler sampler;

		struct Resource
		{
			graphics::RenderPassHandle compute_pass;
			graphics::RenderPassHandle filter_pass;
			glm::u32vec2 half_extent;
			glm::u32vec2 full_extent;
		};

		std::optional<Resource> resource = std::nullopt;

		auto operator->() const noexcept { return resource.operator->(); }

		[[nodiscard]]
		bool has_value() const noexcept
		{
			return resource.has_value();
		}

		SpatialVariancePipelineBinding(
			graphics::trivset::Set<SpatialVarianceComputeInput> compute_set,
			graphics::trivset::Set<SpatialVarianceFilterInput> filter_set,
			vk::Sampler sampler
		) :
			compute_set(std::move(compute_set)),
			filter_set(std::move(filter_set)),
			sampler(sampler)
		{}

		friend SpatialVariancePipeline;

	  public:

		SpatialVariancePipelineBinding(const SpatialVariancePipelineBinding&) = delete;
		SpatialVariancePipelineBinding(SpatialVariancePipelineBinding&&) = default;
		SpatialVariancePipelineBinding& operator=(const SpatialVariancePipelineBinding&) = delete;
		SpatialVariancePipelineBinding& operator=(SpatialVariancePipelineBinding&&) = default;
	};
}
