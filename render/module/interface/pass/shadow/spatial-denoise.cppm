export module render.pass.shadow:spatial_denoise;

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
	/// @brief Spatial denoise pass
	///
	struct SpatialDenoisePass
	{
		std::vector<graphics::RenderPassHandle> passes;
		glm::u32vec2 full_extent, half_extent;

		std::vector<graphics::RenderImageViewHandle> denoise;
		graphics::RenderImageViewHandle depth, normal;

		///
		/// @brief Create spatial denoise pass
		///
		[[nodiscard]]
		static std::expected<SpatialDenoisePass, Error> create(
			const graphics::Context& context,
			graphics::RenderPlan& plan,
			const ShadowResource& resource,
			const HalfGbufferResource& gbuffer
		) noexcept;
	};

	///
	/// @brief Input for spatial denoise pipeline
	///
	struct SpatialDenoiseInput : public graphics::trivset::LayoutBase
	{
		CombinedImageSampler input_tex;
		StorageImage output_tex;
		CombinedImageSampler depth_tex;
		CombinedImageSampler normal_tex;
		UniformBuffer camera;

		static constexpr auto STAGE = vk::ShaderStageFlagBits::eCompute;
		static constexpr auto SLOT_LIST = std::make_tuple(
			&SpatialDenoiseInput::input_tex,
			&SpatialDenoiseInput::output_tex,
			&SpatialDenoiseInput::depth_tex,
			&SpatialDenoiseInput::normal_tex,
			&SpatialDenoiseInput::camera
		);
	};

	///
	/// @brief Spatial denoise pipeline. SVGF-like
	///
	class SpatialDenoisePipeline
	{
	  public:

		///
		/// @brief Create the denoising pipeline
		///
		[[nodiscard]]
		static std::expected<SpatialDenoisePipeline, Error> create(const graphics::Context& context) noexcept;

		///
		/// @brief Create a given number of bindings
		///
		[[nodiscard]]
		std::expected<std::vector<class SpatialDenoisePipelineBinding>, Error> create_bindings(
			const graphics::Context& context,
			uint32_t set_count,
			uint32_t pass_count
		) const noexcept;

		///
		/// @brief Run the denoising
		///
		[[nodiscard]]
		std::expected<void, Error> denoise(
			const vk::raii::CommandBuffer& command_buffer,
			graphics::RenderRuntime& runtime,
			const class SpatialDenoisePipelineBinding& binding
		) const noexcept;

	  private:

		struct PushConstant
		{
			glm::u32vec2 half_size;
			glm::u32vec2 full_size;
			uint32_t stride;
		};

		using Pipeline = graphics::ComputePipeline<PushConstant, {16, 16, 1}>;

		graphics::trivset::Layout<SpatialDenoiseInput> input_layout;
		Pipeline pipeline;

		vk::raii::Sampler sampler;

		explicit SpatialDenoisePipeline(
			graphics::trivset::Layout<SpatialDenoiseInput> input_layout,
			Pipeline pipeline,
			vk::raii::Sampler sampler
		) :
			input_layout(std::move(input_layout)),
			pipeline(std::move(pipeline)),
			sampler(std::move(sampler))
		{}

	  public:

		SpatialDenoisePipeline(const SpatialDenoisePipeline&) = delete;
		SpatialDenoisePipeline(SpatialDenoisePipeline&&) = default;
		SpatialDenoisePipeline& operator=(const SpatialDenoisePipeline&) = delete;
		SpatialDenoisePipeline& operator=(SpatialDenoisePipeline&&) = default;
	};

	///
	/// @brief Binding for denoise pipeline
	///
	class SpatialDenoisePipelineBinding
	{
	  public:

		///
		/// @brief Bind resources to the binding
		///
		/// @param pass Spatial denoise pass. Make sure that the current binding is created with equal or
		/// more denoise passes
		///
		void bind(
			const graphics::Context& context,
			const graphics::RenderRuntime& runtime,
			graphics::ElementBufferRef<Camera> camera,
			const SpatialDenoisePass& pass
		) noexcept;

		///
		/// @brief Get the maximum pass count that the binding provides
		///
		[[nodiscard]]
		uint32_t pass_count() const noexcept
		{
			return sets.size();
		}

	  private:

		static constexpr auto POOL_SIZE = 256zu;

		std::vector<graphics::trivset::Set<SpatialDenoiseInput>> sets;
		std::unique_ptr<std::byte[]> pool_memory;
		std::unique_ptr<std::pmr::monotonic_buffer_resource> pool;

		vk::Sampler sampler;

		struct Resource
		{
			std::pmr::vector<graphics::RenderPassHandle> passes;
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

		friend SpatialDenoisePipeline;

		explicit SpatialDenoisePipelineBinding(
			std::vector<graphics::trivset::Set<SpatialDenoiseInput>> sets,
			vk::Sampler sampler
		) :
			sets(std::move(sets)),
			pool_memory(std::make_unique<std::byte[]>(POOL_SIZE)),
			pool(std::make_unique<std::pmr::monotonic_buffer_resource>(pool_memory.get(), POOL_SIZE)),
			sampler(sampler)
		{}

	  public:

		SpatialDenoisePipelineBinding(const SpatialDenoisePipelineBinding&) = delete;
		SpatialDenoisePipelineBinding(SpatialDenoisePipelineBinding&&) = default;
		SpatialDenoisePipelineBinding& operator=(const SpatialDenoisePipelineBinding&) = delete;
		SpatialDenoisePipelineBinding& operator=(SpatialDenoisePipelineBinding&& other) noexcept
		{
			// `resource` uses `pool`, which borrows `pool_memory`; destroy before moving
			if (this != &other)
			{
				this->~SpatialDenoisePipelineBinding();
				std::construct_at(this, std::move(other));
			}
			return *this;
		}
	};
}
