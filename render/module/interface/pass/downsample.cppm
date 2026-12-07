///
/// @brief Downsamples full-res gbuffer to half-res
///
/// @details The pipeline takes the upper-left pixel in every 2x2 block as the output pixel
///
export module render.pass.downsample;

import common;
import glm;
import graphics;
import graphics.compute_pipeline;
import graphics.render_sched;
import graphics.triv_descriptor_set;
import render.pass.gbuffer;
import std.compat;
import vulkan;

namespace render
{
	///
	/// @brief Halfres gbuffer resource
	/// @details Each attachment serves the same purpose as documented in `GbufferResource`
	///
	export struct HalfGbufferResource
	{
		///
		/// @note SRGB format can't be written by compute buffer, using unorm
		///
		static constexpr auto ALBEDO_FORMAT = vk::Format::eR8G8B8A8Unorm;

		static constexpr auto NORMAL_FORMAT = GbufferResource::NORMAL_FORMAT;
		static constexpr auto PBR_FORMAT = GbufferResource::PBR_FORMAT;

		///
		/// @note
		/// D32 isn't available for storage image on many devices. See [Format
		/// Listing](https://vulkan.gpuinfo.org/listoptimaltilingformats.php?platform=all)
		///
		static constexpr auto DEPTH_FORMAT = vk::Format::eR32Sfloat;

		glm::u32vec2 full_extent, half_extent;
		graphics::RenderAttachmentHandle albedo;                              // ALBEDO_FORMAT
		graphics::RenderAttachmentHandle normal, geom_normal, smooth_normal;  // NORMAL_FORMAT
		graphics::RenderAttachmentHandle pbr;                                 // PBR_FORMAT
		graphics::RenderAttachmentHandle depth;                               // DEPTH_FORMAT

		///
		/// @brief Creates a half-res gbuffer resource
		///
		[[nodiscard]]
		static std::expected<HalfGbufferResource, Error> create(
			const graphics::Context& context,
			graphics::RenderPlan& plan,
			glm::u32vec2 full_extent
		) noexcept;
	};

	///
	/// @brief Pass for downsampling
	///
	export struct DownsamplePass : public HalfGbufferResource
	{
		graphics::RenderPassHandle id;

		graphics::RenderImageViewHandle full_albedo;
		graphics::RenderImageViewHandle full_normal, full_geom_normal, full_smooth_normal;
		graphics::RenderImageViewHandle full_pbr;
		graphics::RenderImageViewHandle full_depth;

		///
		/// @brief Create a downsample pass
		///
		[[nodiscard]]
		static std::expected<DownsamplePass, Error> create(
			const graphics::Context& context,
			graphics::RenderPlan& plan,
			const GbufferResource& gbuffer,
			glm::u32vec2 full_extent
		) noexcept;

		DownsamplePass(const DownsamplePass&) = default;
		DownsamplePass(DownsamplePass&&) = default;
		DownsamplePass& operator=(const DownsamplePass&) = default;
		DownsamplePass& operator=(DownsamplePass&&) = default;

	  private:

		DownsamplePass(
			const HalfGbufferResource& resource,
			graphics::RenderPassHandle id,
			graphics::RenderImageViewHandle full_albedo,
			graphics::RenderImageViewHandle full_normal,
			graphics::RenderImageViewHandle full_geom_normal,
			graphics::RenderImageViewHandle full_smooth_normal,
			graphics::RenderImageViewHandle full_pbr,
			graphics::RenderImageViewHandle full_depth
		) :
			HalfGbufferResource(resource),
			id(id),
			full_albedo(full_albedo),
			full_normal(full_normal),
			full_geom_normal(full_geom_normal),
			full_smooth_normal(full_smooth_normal),
			full_pbr(full_pbr),
			full_depth(full_depth)
		{}
	};

	///
	/// @brief Input description of downsample pipeline
	///
	struct DownsampleInput : public graphics::trivset::LayoutBase
	{
		CombinedImageSampler full_albedo_tex;
		CombinedImageSampler full_normal_tex;
		CombinedImageSampler full_geom_normal_tex;
		CombinedImageSampler full_smooth_normal_tex;
		CombinedImageSampler full_pbr_tex;
		CombinedImageSampler full_depth_tex;

		StorageImage half_albedo_tex;
		StorageImage half_normal_tex;
		StorageImage half_geom_normal_tex;
		StorageImage half_smooth_normal_tex;
		StorageImage half_pbr_tex;
		StorageImage half_depth_tex;

		static constexpr auto STAGE = vk::ShaderStageFlagBits::eCompute;
		static constexpr auto SLOT_LIST = std::make_tuple(
			&DownsampleInput::full_albedo_tex,
			&DownsampleInput::full_normal_tex,
			&DownsampleInput::full_geom_normal_tex,
			&DownsampleInput::full_smooth_normal_tex,
			&DownsampleInput::full_pbr_tex,
			&DownsampleInput::full_depth_tex,
			&DownsampleInput::half_albedo_tex,
			&DownsampleInput::half_normal_tex,
			&DownsampleInput::half_geom_normal_tex,
			&DownsampleInput::half_smooth_normal_tex,
			&DownsampleInput::half_pbr_tex,
			&DownsampleInput::half_depth_tex
		);
	};

	///
	/// @brief Gbuffer attachment downsampling pipeline
	///
	export class DownsamplePipeline
	{
	  public:

		///
		/// @brief Create a downsample pipeline
		///
		[[nodiscard]]
		static std::expected<DownsamplePipeline, Error> create(const graphics::Context& context) noexcept;

		///
		/// @brief Create a given number of bindings
		///
		[[nodiscard]]
		std::expected<std::vector<class DownsamplePipelineBinding>, Error> create_bindings(
			const graphics::Context& context,
			uint32_t count
		) const noexcept;

		///
		/// @brief Downsample the attachment
		///
		std::expected<void, Error> downsample(
			const vk::raii::CommandBuffer& command_buffer,
			graphics::RenderRuntime& resource,
			const class DownsamplePipelineBinding& binding
		) const noexcept;

	  private:

		using PushConstant = glm::u32vec2;
		using Pipeline = graphics::ComputePipeline<PushConstant, {16, 16, 1}>;

		graphics::trivset::Layout<DownsampleInput> descriptor_set_layout;
		Pipeline pipeline;

		vk::raii::Sampler texture_sampler;

		explicit DownsamplePipeline(
			graphics::trivset::Layout<DownsampleInput> descriptor_set_layout,
			Pipeline pipeline,
			vk::raii::Sampler texture_sampler
		) :
			descriptor_set_layout(std::move(descriptor_set_layout)),
			pipeline(std::move(pipeline)),
			texture_sampler(std::move(texture_sampler))
		{}

	  public:

		DownsamplePipeline(const DownsamplePipeline&) = delete;
		DownsamplePipeline(DownsamplePipeline&&) = default;
		DownsamplePipeline& operator=(const DownsamplePipeline&) = delete;
		DownsamplePipeline& operator=(DownsamplePipeline&&) = default;
	};

	///
	/// @brief Binding for downsampling pipeline
	///
	export class DownsamplePipelineBinding
	{
	  public:

		///
		/// @brief Bind resource to binding
		///
		void bind(
			const graphics::Context& context,
			const graphics::RenderRuntime& resource,
			const DownsamplePass& pass
		) noexcept;

	  private:

		graphics::trivset::Set<DownsampleInput> descriptor_set;
		vk::Sampler texture_sampler;

		struct Resource
		{
			glm::u32vec2 half_extent;
			graphics::RenderPassHandle pass_id;
		};

		std::optional<Resource> resource = std::nullopt;

		auto operator->() const noexcept { return resource.operator->(); }

		[[nodiscard]]
		bool has_value() const noexcept
		{
			return resource.has_value();
		}

		explicit DownsamplePipelineBinding(
			graphics::trivset::Set<DownsampleInput> descriptor_set,
			vk::Sampler texture_sampler
		) :
			descriptor_set(std::move(descriptor_set)),
			texture_sampler(texture_sampler)
		{}

		friend class DownsamplePipeline;

	  public:

		DownsamplePipelineBinding(const DownsamplePipelineBinding&) = delete;
		DownsamplePipelineBinding(DownsamplePipelineBinding&&) = default;
		DownsamplePipelineBinding& operator=(const DownsamplePipelineBinding&) = delete;
		DownsamplePipelineBinding& operator=(DownsamplePipelineBinding&&) = default;
	};
}
