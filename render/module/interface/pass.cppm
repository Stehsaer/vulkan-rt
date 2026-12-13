export module render.pass;

import render.pass.auto_exposure;
import render.pass.composite;
import render.pass.direct_light;
import render.pass.downsample;
import render.pass.final;
import render.pass.gbuffer;
import render.pass.indirect;
import render.pass.interface;
import render.pass.lighting;
import render.pass.motion_vector;
import render.pass.resource.host_drawcall;
import render.pass.resource.host_param;
import render.pass.resource.luminance;
import render.pass.resource.raytrace;
import render.pass.shadow;

import common;
import container.cycle;
import glm;
import graphics;
import graphics.noise_3d;
import graphics.render_sched;
import render.model;
import render.util.per_render_state;
import std;
import std.compat;
import vulkan;

export namespace render
{
	///
	/// @brief Static per-frame resource
	///
	struct FrameResource
	{
		HostParamResource param;
		HostDrawcallResource drawcall;
		IndirectResource indirect;
		AutoExposureResource auto_exposure;

		///
		/// @brief Create static per-frame resource
		///
		[[nodiscard]]
		static std::expected<FrameResource, Error> create(const graphics::Context& context) noexcept;
	};

	///
	/// @brief Static per-instance resource
	///
	struct StaticResource
	{
		MaterialLayout material_layout;
		RaytraceResourceLayout raytrace_layout;
		util::Cycle<FrameResource> frame;

		///
		/// @brief Create static per-instance resource
		///
		[[nodiscard]]
		static std::expected<StaticResource, Error> create(
			const graphics::Context& context,
			uint32_t inflight
		) noexcept;

		void cycle() noexcept { frame.cycle(); }

		///
		/// @brief Update static resource
		///
		/// @param primitive_drawcalls List of primitive drawcalls
		/// @param transforms List of per-node transform matrices
		///
		[[nodiscard]]
		std::expected<void, Error> update(
			const graphics::Context& context,
			PerRenderState<std::span<const PrimitiveDrawcall>> primitive_drawcalls,
			std::span<const glm::mat4> transforms,
			const Camera& camera,
			const ExposureParam& exposure_param,
			const DirectLight& primary_light
		) noexcept;

		///
		/// @brief Upload static resource. Should be done at the very beginning.
		///
		void upload(const vk::raii::CommandBuffer& command_buffer) const noexcept;
	};

	///
	/// @brief The render runtime. One for every rendering profile (include render settings, extents etc.)
	///
	struct Runtime
	{
		graphics::RenderAttachmentHandle swapchain;
		LuminanceResource luminance;

		GbufferPass gbuffer;
		DownsamplePass downsample;
		MotionVectorPass motion_vector;

		ShadowPass shadow;

		LightingPass lighting;
		DirectLightingPass direct_lighting;

		AutoExposurePass auto_exposure;

		FinalPass final;
		CompositePass composite;

		graphics::RenderRuntime runtime;
		glm::u32vec2 extent;

		///
		/// @brief Create render tuneim
		///
		/// @param inflight Count of total frames inflight (3 for triple-buffer)
		/// @param swapchain_format Format for swapchain output
		///
		[[nodiscard]]
		static std::expected<Runtime, Error> create(
			const graphics::Context& context,
			glm::u32vec2 extent,
			uint32_t inflight,
			vk::Format swapchain_format
		) noexcept;

		///
		/// @brief Run the runtime
		///
		/// @param swapchain Attachment view to the current swapchain
		/// @param final_overlay Callback to draw final overlay in final pass
		///
		[[nodiscard]]
		std::expected<void, Error> run(
			const vk::raii::CommandBuffer& command_buffer,
			const struct Pipeline& pipeline,
			const struct PipelineBinding& binding,
			const graphics::AttachmentView& swapchain,
			const std::function<std::expected<void, Error>(const vk::raii::CommandBuffer&)>& final_overlay =
				nullptr
		) noexcept;
	};

	///
	/// @brief Pipeline resources. Globally static
	///
	struct Pipeline
	{
		IndirectPipeline indirect;
		GbufferPipeline gbuffer;
		DownsamplePipeline downsample;
		MotionVectorPipeline motion_vector;
		ShadowPipeline shadow;
		DirectLightingPipeline direct_lighting;
		AutoExposurePipeline auto_exposure;
		CompositePipeline composite;

		///
		/// @brief Create pipeline resources
		///
		[[nodiscard]]
		static std::expected<Pipeline, Error> create(
			const graphics::Context& context,
			const StaticResource& static_resource,
			vk::Format swapchain_format
		) noexcept;

		///
		/// @brief Create a given amount of bindings
		///
		[[nodiscard]]
		std::expected<std::vector<struct PipelineBinding>, Error> create_bindings(
			const graphics::Context& context,
			uint32_t count
		) const noexcept;
	};

	///
	/// @brief Binding for pipelines. Most bindings are static but some may change with specific render
	/// settings
	///
	struct PipelineBinding
	{
		IndirectPipelineBinding indirect;
		GbufferPipelineBinding gbuffer;
		DownsamplePipelineBinding downsample;
		MotionVectorPipelineBinding motion_vector;
		ShadowPipelineBinding shadow;
		DirectLightingPipelineBinding direct_lighting;
		AutoExposurePipelineBinding auto_exposure;
		CompositePipelineBinding composite;

		///
		/// @brief Bind resources to the binding
		///
		/// @param exposure_mask Mask providing exposure weight
		/// @param noise_tex 3D Noise texture, should be dual-channel and 128x128x64 in size
		/// @param frame_index Frame index, ideally incrementing 1 per frame
		///
		void bind(
			const graphics::Context& context,
			const StaticResource& resource,
			const Model& model,
			const Tlas& tlas,
			const RaytraceResource& raytrace_resource,
			const Runtime& runtime,
			vk::ImageView exposure_mask,
			const graphics::Noise3D& noise_tex,
			uint32_t frame_index
		) noexcept;
	};
}
