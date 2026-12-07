///
/// @brief Motion vector generation pass
/// @details Generates half-res motion vector from gbuffer and previous gbuffer
///
export module render.pass.motion_vector;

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

namespace render
{
	///
	/// @brief Resource for motion vector
	/// @details The attachment is in half-res
	///
	export struct MotionVectorResource
	{
		static constexpr auto FORMAT = vk::Format::eR16G16Sfloat;

		glm::u32vec2 full_extent, half_extent;
		graphics::RenderAttachmentHandle attachment;

		static std::expected<MotionVectorResource, Error> create(
			const graphics::Context& context,
			graphics::RenderPlan& plan,
			glm::u32vec2 full_extent
		) noexcept;
	};

	///
	/// @brief Pass for motion vector
	///
	export struct MotionVectorPass : public MotionVectorResource
	{
		graphics::RenderPassHandle id;
		graphics::RenderImageViewHandle half_depth;

		[[nodiscard]]
		static std::expected<MotionVectorPass, Error> create(
			const graphics::Context& context,
			graphics::RenderPlan& plan,
			const HalfGbufferResource& half_gbuffer,
			glm::u32vec2 full_extent
		) noexcept;

		MotionVectorPass(const MotionVectorPass&) = default;
		MotionVectorPass(MotionVectorPass&&) = default;
		MotionVectorPass& operator=(const MotionVectorPass&) = default;
		MotionVectorPass& operator=(MotionVectorPass&&) = default;

	  private:

		MotionVectorPass(
			const MotionVectorResource& resource,
			graphics::RenderPassHandle id,
			graphics::RenderImageViewHandle half_depth
		) :
			MotionVectorResource(resource),
			id(id),
			half_depth(half_depth)
		{}
	};

	///
	/// @brief Input of motion vector pass
	///
	///
	struct MotionVectorInput : public graphics::trivset::LayoutBase
	{
		CombinedImageSampler depth_tex;
		CombinedImageSampler prev_depth_tex;
		StorageImage motion_vector_tex;
		UniformBuffer camera;

		static constexpr auto STAGE = vk::ShaderStageFlagBits::eCompute;
		static constexpr auto SLOT_LIST = std::make_tuple(
			&MotionVectorInput::depth_tex,
			&MotionVectorInput::prev_depth_tex,
			&MotionVectorInput::motion_vector_tex,
			&MotionVectorInput::camera
		);
	};

	//
	/// @brief Motion vector generation pipeline
	///
	export class MotionVectorPipeline
	{
	  public:

		///
		/// @brief Create a motion-vector pipeline
		///
		[[nodiscard]]
		static std::expected<MotionVectorPipeline, Error> create(const graphics::Context& context) noexcept;

		///
		/// @brief Create a given number of bindings
		///
		[[nodiscard]]
		std::expected<std::vector<class MotionVectorPipelineBinding>, Error> create_bindings(
			const graphics::Context& context,
			uint32_t count
		) const noexcept;

		///
		/// @brief Compute and generate motion vector
		///
		std::expected<void, Error> compute(
			const vk::raii::CommandBuffer& command_buffer,
			graphics::RenderRuntime& resource,
			const class MotionVectorPipelineBinding& binding
		) const noexcept;

	  private:

		struct PushConstant
		{
			glm::u32vec2 half_size;
			glm::u32vec2 full_size;
		};

		using Pipeline = graphics::ComputePipeline<PushConstant, {16, 16, 1}>;

		graphics::trivset::Layout<MotionVectorInput> set_layout;
		Pipeline pipeline;

		vk::raii::Sampler sampler;

		explicit MotionVectorPipeline(
			graphics::trivset::Layout<MotionVectorInput> set_layout,
			Pipeline pipeline,
			vk::raii::Sampler sampler
		) :
			set_layout(std::move(set_layout)),
			pipeline(std::move(pipeline)),
			sampler(std::move(sampler))
		{}

		friend class MotionVectorPipelineBinding;

	  public:

		MotionVectorPipeline(const MotionVectorPipeline&) = delete;
		MotionVectorPipeline(MotionVectorPipeline&&) = default;
		MotionVectorPipeline& operator=(const MotionVectorPipeline&) = delete;
		MotionVectorPipeline& operator=(MotionVectorPipeline&&) = default;
	};

	///
	/// @brief Binding for motion vector pipeline
	///
	export class MotionVectorPipelineBinding
	{
	  public:

		///
		/// @brief Bind resources to the binding
		///
		void bind(
			const graphics::Context& context,
			const graphics::RenderRuntime& resource,
			const MotionVectorPass& pass,
			graphics::ElementBufferRef<Camera> camera
		) noexcept;

	  private:

		graphics::trivset::Set<MotionVectorInput> set;
		vk::Sampler sampler;

		struct Resource
		{
			glm::u32vec2 full_size;
			glm::u32vec2 half_size;
			graphics::RenderPassHandle pass_id;
		};

		std::optional<Resource> resource = std::nullopt;

		auto operator->() const noexcept { return resource.operator->(); }

		[[nodiscard]]
		bool has_value() const noexcept
		{
			return resource.has_value();
		}

		explicit MotionVectorPipelineBinding(
			graphics::trivset::Set<MotionVectorInput> set,
			vk::Sampler sampler
		) :
			set(std::move(set)),
			sampler(sampler)
		{}

		friend MotionVectorPipeline;

	  public:

		MotionVectorPipelineBinding(const MotionVectorPipelineBinding&) = delete;
		MotionVectorPipelineBinding(MotionVectorPipelineBinding&&) = default;
		MotionVectorPipelineBinding& operator=(const MotionVectorPipelineBinding&) = delete;
		MotionVectorPipelineBinding& operator=(MotionVectorPipelineBinding&&) = default;
	};
}
