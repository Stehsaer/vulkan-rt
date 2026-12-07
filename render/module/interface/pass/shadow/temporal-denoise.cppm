export module render.pass.shadow:temporal_denoise;

import :resource;
import common;
import glm;
import graphics;
import graphics.compute_pipeline;
import graphics.render_sched;
import graphics.triv_descriptor_set;
import render.pass.downsample;
import render.pass.motion_vector;
import std;
import std.compat;
import vulkan;

namespace render::shadow
{
	///
	/// @brief Pass for temporal denoising
	///
	struct TemporalDenoisePass
	{
		graphics::RenderPassHandle handle;
		glm::u32vec2 full_extent, half_extent;

		graphics::RenderImageViewHandle history;
		graphics::RenderImageViewHandle sample;
		graphics::RenderImageViewHandle mean;
		graphics::RenderImageViewHandle stddev;
		graphics::RenderImageViewHandle motion_vector;
		graphics::RenderImageViewHandle denoise;

		///
		/// @brief Create temporal denoise pass
		///
		[[nodiscard]]
		static std::expected<TemporalDenoisePass, Error> create(
			const graphics::Context& context,
			graphics::RenderPlan& plan,
			const ShadowResource& resource,
			const MotionVectorResource& motion_vector
		) noexcept;
	};

	///
	/// @brief Input for temporal denoising
	///
	struct TemporalDenoiseInput : public graphics::trivset::LayoutBase
	{
		CombinedImageSampler prev_history_tex;
		CombinedImageSampler curr_shadow_tex;
		CombinedImageSampler mean_tex;
		CombinedImageSampler stddev_tex;
		CombinedImageSampler motion_vector_tex;

		StorageImage denoise_tex;
		StorageImage curr_history_tex;

		static constexpr auto STAGE = vk::ShaderStageFlagBits::eCompute;
		static constexpr auto SLOT_LIST = std::make_tuple(
			&TemporalDenoiseInput::prev_history_tex,
			&TemporalDenoiseInput::curr_shadow_tex,
			&TemporalDenoiseInput::mean_tex,
			&TemporalDenoiseInput::stddev_tex,
			&TemporalDenoiseInput::motion_vector_tex,
			&TemporalDenoiseInput::denoise_tex,
			&TemporalDenoiseInput::curr_history_tex
		);
	};

	///
	/// @brief Pipeline for temporal denoising
	///
	class TemporalDenoisePipeline
	{
	  public:

		///
		/// @brief Create temporal denoising pipeline
		///
		[[nodiscard]]
		static std::expected<TemporalDenoisePipeline, Error> create(
			const graphics::Context& context
		) noexcept;

		///
		/// @brief Create a given amount of bindings
		///
		[[nodiscard]]
		std::expected<std::vector<class TemporalDenoisePipelineBinding>, Error> create_bindings(
			const graphics::Context& context,
			uint32_t count
		) const noexcept;

		///
		/// @brief Run temporal denoising
		///
		[[nodiscard]]
		std::expected<void, Error> denoise(
			const vk::raii::CommandBuffer& command_buffer,
			graphics::RenderRuntime& runtime,
			const class TemporalDenoisePipelineBinding& binding
		) const noexcept;

	  private:

		using Pipeline = graphics::ComputePipeline<glm::u32vec2, {16, 16, 1}>;

		graphics::trivset::Layout<TemporalDenoiseInput> set_layout;
		Pipeline pipeline;

		vk::raii::Sampler sampler;

		explicit TemporalDenoisePipeline(
			graphics::trivset::Layout<TemporalDenoiseInput> set_layout,
			Pipeline pipeline,
			vk::raii::Sampler sampler
		) :
			set_layout(std::move(set_layout)),
			pipeline(std::move(pipeline)),
			sampler(std::move(sampler))
		{}

	  public:

		TemporalDenoisePipeline(const TemporalDenoisePipeline&) = delete;
		TemporalDenoisePipeline(TemporalDenoisePipeline&&) = default;
		TemporalDenoisePipeline& operator=(const TemporalDenoisePipeline&) = delete;
		TemporalDenoisePipeline& operator=(TemporalDenoisePipeline&&) = default;
	};

	///
	/// @brief Binding for temporal denoise pipeline
	///
	class TemporalDenoisePipelineBinding
	{
	  public:

		///
		/// @brief Bind resources to the binding
		///
		void bind(
			const graphics::Context& context,
			const graphics::RenderRuntime& runtime,
			const TemporalDenoisePass& pass
		) noexcept;

	  private:

		graphics::trivset::Set<TemporalDenoiseInput> set;
		vk::Sampler sampler;

		struct Resource
		{
			graphics::RenderPassHandle pass;
			glm::u32vec2 half_extent;
		};

		std::optional<Resource> resource = std::nullopt;

		auto operator->() const noexcept { return resource.operator->(); }

		[[nodiscard]]
		bool has_value() const noexcept
		{
			return resource.has_value();
		}

		TemporalDenoisePipelineBinding(
			graphics::trivset::Set<TemporalDenoiseInput> set,
			vk::Sampler sampler
		) :
			set(std::move(set)),
			sampler(sampler)
		{}

		friend class TemporalDenoisePipeline;

	  public:

		TemporalDenoisePipelineBinding(const TemporalDenoisePipelineBinding&) = delete;
		TemporalDenoisePipelineBinding(TemporalDenoisePipelineBinding&&) = default;
		TemporalDenoisePipelineBinding& operator=(const TemporalDenoisePipelineBinding&) = delete;
		TemporalDenoisePipelineBinding& operator=(TemporalDenoisePipelineBinding&&) = default;
	};
}
