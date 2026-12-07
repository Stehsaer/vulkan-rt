export module render.pass.shadow:upsample;

import :resource;
import common;
import glm;
import graphics;
import graphics.compute_pipeline;
import graphics.render_sched;
import graphics.triv_descriptor_set;
import render.pass.downsample;
import render.pass.gbuffer;
import render.pass.interface;
import std;
import std.compat;
import vulkan;

namespace render::shadow
{
	///
	/// @brief Pass for upsampling
	///
	struct UpsamplePass
	{
		graphics::RenderPassHandle mask_pass, gen_pass;
		glm::u32vec2 full_extent, half_extent;

		graphics::RenderImageViewHandle full_depth, full_normal;
		graphics::RenderImageViewHandle denoised_shadow;
		graphics::RenderImageViewHandle mask;
		graphics::RenderImageViewHandle full_shadow;

		static std::expected<UpsamplePass, Error> create(
			const graphics::Context& context,
			graphics::RenderPlan& plan,
			const ShadowResource& resource,
			const GbufferResource& gbuffer
		) noexcept;
	};

	///
	/// @brief Input for upsampling step 1 (masking)
	///
	struct UpsampleMaskInput : public graphics::trivset::LayoutBase
	{
		CombinedImageSampler full_depth_tex;
		CombinedImageSampler full_normal_tex;
		UniformBuffer camera;
		StorageImage visibility_mask;

		static constexpr auto STAGE = vk::ShaderStageFlagBits::eCompute;
		static constexpr auto SLOT_LIST = std::make_tuple(
			&UpsampleMaskInput::full_depth_tex,
			&UpsampleMaskInput::full_normal_tex,
			&UpsampleMaskInput::camera,
			&UpsampleMaskInput::visibility_mask
		);
	};

	///
	/// @brief Input for upsample step 2 (generating)
	///
	struct UpsampleGenInput : public graphics::trivset::LayoutBase
	{
		CombinedImageSampler half_shadow;
		StorageImage full_shadow;
		CombinedImageSampler visibility_mask;

		static constexpr auto STAGE = vk::ShaderStageFlagBits::eCompute;
		static constexpr auto SLOT_LIST = std::make_tuple(
			&UpsampleGenInput::half_shadow,
			&UpsampleGenInput::full_shadow,
			&UpsampleGenInput::visibility_mask
		);
	};

	///
	/// @brief Upsample pipeline
	/// @details Internally there are 2 steps: masking and generating
	///
	class UpsamplePipeline
	{
	  public:

		///
		/// @brief Create an upsampling pipeline
		///
		[[nodiscard]]
		static std::expected<UpsamplePipeline, Error> create(const graphics::Context& context) noexcept;

		///
		/// @brief Create a given amount of bindings
		///
		[[nodiscard]]
		std::expected<std::vector<class UpsamplePipelineBinding>, Error> create_bindings(
			const graphics::Context& context,
			uint32_t count
		) const noexcept;

		///
		/// @brief Run upsample
		///
		[[nodiscard]]
		std::expected<void, Error> upsample(
			const vk::raii::CommandBuffer& command_buffer,
			graphics::RenderRuntime& runtime,
			const class UpsamplePipelineBinding& binding
		) const noexcept;

	  private:

		struct Resolution
		{
			glm::u32vec2 half;
			glm::u32vec2 full;
		};

		using MaskPipeline = graphics::ComputePipeline<Resolution, {16, 16, 1}>;
		using GenPipeline = graphics::ComputePipeline<Resolution, {16, 16, 1}>;

		graphics::trivset::Layout<UpsampleMaskInput> mask_set_layout;
		graphics::trivset::Layout<UpsampleGenInput> gen_set_layout;
		MaskPipeline mask_pipeline;
		GenPipeline gen_pipeline;
		vk::raii::Sampler sampler;

		explicit UpsamplePipeline(
			graphics::trivset::Layout<UpsampleMaskInput> mask_set_layout,
			graphics::trivset::Layout<UpsampleGenInput> gen_set_layout,
			MaskPipeline mask_pipeline,
			GenPipeline gen_pipeline,
			vk::raii::Sampler sampler
		) :
			mask_set_layout(std::move(mask_set_layout)),
			gen_set_layout(std::move(gen_set_layout)),
			mask_pipeline(std::move(mask_pipeline)),
			gen_pipeline(std::move(gen_pipeline)),
			sampler(std::move(sampler))
		{}

	  public:

		UpsamplePipeline(const UpsamplePipeline&) = delete;
		UpsamplePipeline(UpsamplePipeline&&) = default;
		UpsamplePipeline& operator=(const UpsamplePipeline&) = delete;
		UpsamplePipeline& operator=(UpsamplePipeline&&) = default;
	};

	///
	/// @brief Binding for upsampling pipeline
	///
	class UpsamplePipelineBinding
	{
	  public:

		///
		/// @brief Bind resources to the binding
		///
		void bind(
			const graphics::Context& context,
			const graphics::RenderRuntime& runtime,
			const UpsamplePass& pass,
			graphics::ElementBufferRef<Camera> camera
		) noexcept;

	  private:

		struct Resource
		{
			graphics::RenderPassHandle mask_pass, gen_pass;
			glm::u32vec2 full_extent, half_extent;
		};

		graphics::trivset::Set<UpsampleMaskInput> mask_set;
		graphics::trivset::Set<UpsampleGenInput> gen_set;
		vk::Sampler sampler;

		std::optional<Resource> resource = std::nullopt;

		auto operator->() const noexcept { return resource.operator->(); }

		[[nodiscard]]
		bool has_value() const noexcept
		{
			return resource.has_value();
		}

		friend class UpsamplePipeline;

		UpsamplePipelineBinding(
			graphics::trivset::Set<UpsampleMaskInput> mask_set,
			graphics::trivset::Set<UpsampleGenInput> gen_set,
			vk::Sampler sampler
		) :
			mask_set(std::move(mask_set)),
			gen_set(std::move(gen_set)),
			sampler(sampler)
		{}

	  public:

		UpsamplePipelineBinding(const UpsamplePipelineBinding&) = delete;
		UpsamplePipelineBinding(UpsamplePipelineBinding&&) = default;
		UpsamplePipelineBinding& operator=(const UpsamplePipelineBinding&) = delete;
		UpsamplePipelineBinding& operator=(UpsamplePipelineBinding&&) = default;
	};
}
