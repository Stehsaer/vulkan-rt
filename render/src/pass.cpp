module;

#include "common/lambda.hpp"

module render.pass;

import util.array;

namespace render
{
	static constexpr auto DENOISE_PASS_COUNT = 3_u32;

	std::expected<FrameResource, Error> FrameResource::create(const graphics::Context& context) noexcept
	{
		auto param = HostParamResource::create(context);
		auto auto_exposure = AutoExposureResource::create(context);

		if (!param) return param.error().forward("Create param failed");
		if (!auto_exposure) return auto_exposure.error().forward("Create auto exposure resource failed");

		return FrameResource{
			.param = std::move(*param),
			.drawcall = {},
			.indirect = {},
			.auto_exposure = std::move(*auto_exposure),
		};
	}

	std::expected<StaticResource, Error> StaticResource::create(
		const graphics::Context& context,
		uint32_t inflight
	) noexcept
	{
		auto material_layout = MaterialLayout::create(context);
		if (!material_layout) return material_layout.error().forward("Create material layout failed");

		auto raytrace_layout = RaytraceResourceLayout::create(context);
		if (!raytrace_layout) return raytrace_layout.error().forward("Create raytrace layout failed");

		auto param = HostParamResource::create(context);
		if (!param) return param.error().forward("Create param failed");

		auto frame_resource = std::views::iota(0_u32, inflight)
			| std::views::transform([&context](auto) { return FrameResource::create(context); })
			| Error::collect();
		if (!frame_resource) return frame_resource.error().forward("Create auto exposure resource failed");

		return StaticResource{
			.material_layout = std::move(*material_layout),
			.raytrace_layout = std::move(*raytrace_layout),
			.frame = std::move(*frame_resource) | util::Cycle<FrameResource>::into,
		};
	}

	std::expected<void, Error> StaticResource::update(
		const graphics::Context& context,
		PerRenderState<std::span<const PrimitiveDrawcall>> primitive_drawcalls,
		std::span<const glm::mat4> transforms,
		const Camera& camera,
		const ExposureParam& exposure_param,
		const DirectLight& primary_light
	) noexcept
	{
		if (const auto result = frame.current().param.update(camera, exposure_param, primary_light); !result)
			return result.error().forward("Update param failed");

		if (const auto result = frame.current().drawcall.update(context, primitive_drawcalls, transforms);
			!result)
			return result.error().forward("Update drawcall failed");

		if (const auto result =
				frame.current().indirect.resize(context, primitive_drawcalls.map(MEM_FN_LAMBDA(size)));
			!result)
			return result.error().forward("Resize indirect buffer failed");

		return {};
	}

	void StaticResource::upload(const vk::raii::CommandBuffer& command_buffer) const noexcept
	{
		const auto barriers = util::array_concat(
			frame.current().param.upload(command_buffer),
			frame.current().drawcall.upload(command_buffer)
		);
		command_buffer.pipelineBarrier2(vk::DependencyInfo().setBufferMemoryBarriers(barriers));
	}

	std::expected<Runtime, Error> Runtime::create(
		const graphics::Context& context,
		glm::u32vec2 extent,
		uint32_t inflight,
		vk::Format swapchain_format
	) noexcept
	{
		graphics::RenderPlan plan;

		/* Pass */

		const auto swapchain_desc = graphics::RenderExternalImageDescription{
			.name = "Swapchain",
			.format = swapchain_format,
			.pre = graphics::RenderImageAccess::undefined,
			.post = {
					 .stage = vk::PipelineStageFlagBits2::eBottomOfPipe,
					 .access = {},
					 .layout = vk::ImageLayout::ePresentSrcKHR,
					 },
		};

		const auto swapchain = plan.add_ext_attachment(context, swapchain_desc);
		if (!swapchain) return swapchain.error().forward("Create swapchain handle failed");

		const auto luminance = LuminanceResource::create(context, plan, extent);
		if (!luminance) return luminance.error().forward("Create luminance resource failed");

		const auto gbuffer = GbufferPass::create(context, plan, *luminance, extent);
		if (!gbuffer) return gbuffer.error().forward("Create gbuffer pass failed");

		const auto downsample = DownsamplePass::create(context, plan, *gbuffer, extent);
		if (!downsample) return downsample.error().forward("Create downsample pass failed");

		const auto motion_vector = MotionVectorPass::create(context, plan, *downsample, extent);
		if (!motion_vector) return motion_vector.error().forward("Create motion vector pass failed");

		auto shadow = ShadowPass::create(
			context,
			plan,
			*downsample,
			*gbuffer,
			*motion_vector,
			extent,
			DENOISE_PASS_COUNT
		);
		if (!shadow) return shadow.error().forward("Create shadow pass failed");

		const auto direct_lighting = DirectLightingPass(*gbuffer, shadow->get_output());

		const auto lighting =
			LightingPass::create(context, plan, *luminance, direct_lighting.get_pass_desc());
		if (!lighting) return lighting.error().forward("Create lighting pass failed");

		const auto auto_exposure = AutoExposurePass::create(context, plan, *luminance);
		if (!auto_exposure) return auto_exposure.error().forward("Create auto exposure pass failed");

		const auto composite = CompositePass(*luminance);

		const auto final = FinalPass::create(context, plan, *swapchain, composite.get_pass_desc());
		if (!final) return final.error().forward("Create final pass failed");

		/* Schedule & Runtime */

		auto schedule_result = plan.compile(context);
		if (!schedule_result) return schedule_result.error().forward("Compile plan failed");
		auto schedule = std::move(*schedule_result);

		auto runtime_result = graphics::RenderRuntime::create(context, schedule, inflight);
		if (!runtime_result) return runtime_result.error().forward("Create runtime failed");
		auto runtime = std::move(*runtime_result);

		return Runtime{
			.swapchain = *swapchain,
			.luminance = *luminance,
			.gbuffer = *gbuffer,
			.downsample = *downsample,
			.motion_vector = *motion_vector,
			.shadow = std::move(*shadow),
			.lighting = *lighting,
			.direct_lighting = direct_lighting,
			.auto_exposure = *auto_exposure,
			.final = *final,
			.composite = composite,
			.runtime = std::move(runtime),
			.extent = extent,
		};
	}

	std::expected<Pipeline, Error> Pipeline::create(
		const graphics::Context& context,
		const StaticResource& static_resource,
		vk::Format swapchain_format
	) noexcept
	{
		auto indirect = IndirectPipeline::create(context);
		auto gbuffer = GbufferPipeline::create(context, static_resource.material_layout);
		auto downsample = DownsamplePipeline::create(context);
		auto motion_vector = MotionVectorPipeline::create(context);
		auto shadow =
			ShadowPipeline::create(context, static_resource.material_layout, static_resource.raytrace_layout);
		auto direct_lighting = DirectLightingPipeline::create(context);
		auto auto_exposure = AutoExposurePipeline::create(context);
		auto composite = CompositePipeline::create(context, swapchain_format);

		if (!indirect) return indirect.error().forward("Create indirect pipeline failed");
		if (!gbuffer) return gbuffer.error().forward("Create gbuffer pipeline failed");
		if (!downsample) return downsample.error().forward("Create downsample pipeline failed");
		if (!motion_vector) return motion_vector.error().forward("Create motion vector pipeline failed");
		if (!shadow) return shadow.error().forward("Create shadow pipeline failed");
		if (!direct_lighting)
			return direct_lighting.error().forward("Create direct lighting pipeline failed");
		if (!auto_exposure) return auto_exposure.error().forward("Create auto exposure pipeline failed");
		if (!composite) return composite.error().forward("Create composite pipeline failed");

		return Pipeline{
			.indirect = std::move(*indirect),
			.gbuffer = std::move(*gbuffer),
			.downsample = std::move(*downsample),
			.motion_vector = std::move(*motion_vector),
			.shadow = std::move(*shadow),
			.direct_lighting = std::move(*direct_lighting),
			.auto_exposure = std::move(*auto_exposure),
			.composite = std::move(*composite),
		};
	}

	std::expected<std::vector<PipelineBinding>, Error> Pipeline::create_bindings(
		const graphics::Context& context,
		uint32_t count
	) const noexcept
	{
		auto indirect_bindings = indirect.create_bindings(context, count);
		auto gbuffer_bindings = gbuffer.create_bindings(context, count);
		auto downsample_bindings = downsample.create_bindings(context, count);
		auto motion_vector_bindings = motion_vector.create_bindings(context, count);
		auto shadow_bindings = shadow.create_bindings(context, count, DENOISE_PASS_COUNT);
		auto direct_lighting_bindings = direct_lighting.create_bindings(context, count);
		auto auto_exposure_bindings = auto_exposure.create_bindings(context, count);
		auto composite_bindings = composite.create_bindings(context, count);

		if (!indirect_bindings) return indirect_bindings.error().forward("Create indirect bindings failed");
		if (!gbuffer_bindings) return gbuffer_bindings.error().forward("Create gbuffer bindings failed");
		if (!downsample_bindings)
			return downsample_bindings.error().forward("Create downsample bindings failed");
		if (!motion_vector_bindings)
			return motion_vector_bindings.error().forward("Create motion_vector bindings failed");
		if (!shadow_bindings) return shadow_bindings.error().forward("Create shadow bindings failed");
		if (!direct_lighting_bindings)
			return direct_lighting_bindings.error().forward("Create direct_lighting bindings failed");
		if (!auto_exposure_bindings)
			return auto_exposure_bindings.error().forward("Create auto_exposure bindings failed");
		if (!composite_bindings)
			return composite_bindings.error().forward("Create composite bindings failed");

		return std::views::zip_transform(
				   CTOR_LAMBDA(PipelineBinding),
				   *indirect_bindings | std::views::as_rvalue,
				   *gbuffer_bindings | std::views::as_rvalue,
				   *downsample_bindings | std::views::as_rvalue,
				   *motion_vector_bindings | std::views::as_rvalue,
				   *shadow_bindings | std::views::as_rvalue,
				   *direct_lighting_bindings | std::views::as_rvalue,
				   *auto_exposure_bindings | std::views::as_rvalue,
				   *composite_bindings | std::views::as_rvalue
			   )
			| std::ranges::to<std::vector>();
	}

	void PipelineBinding::bind(
		const graphics::Context& context,
		const StaticResource& resource,
		const Model& model,
		const Tlas& tlas,
		const RaytraceResource& raytrace_resource,
		const Runtime& runtime,
		vk::ImageView exposure_mask,
		const graphics::Noise3D& noise_tex,
		uint32_t frame_index
	) noexcept
	{
		const auto& curr_frame = resource.frame.current();
		const auto& prev_frame = resource.frame.prev();

		indirect.bind(context, model, curr_frame.param->camera, curr_frame.drawcall, curr_frame.indirect);

		gbuffer.bind(
			context,
			runtime.runtime,
			runtime.gbuffer,
			model,
			curr_frame.drawcall,
			curr_frame.indirect,
			curr_frame.param->camera
		);

		downsample.bind(context, runtime.runtime, runtime.downsample);
		motion_vector.bind(context, runtime.runtime, runtime.motion_vector, curr_frame.param->camera);

		shadow.bind(
			context,
			runtime.runtime,
			runtime.shadow,
			model.material_list,
			tlas,
			raytrace_resource,
			curr_frame.param->camera,
			curr_frame.param->primary_light,
			noise_tex,
			frame_index
		);

		direct_lighting.bind(
			context,
			runtime.runtime,
			runtime.direct_lighting,
			curr_frame.param->camera,
			curr_frame.param->primary_light
		);

		auto_exposure.bind(
			context,
			runtime.runtime,
			curr_frame.auto_exposure,
			prev_frame.auto_exposure,
			runtime.auto_exposure,
			curr_frame.param->exposure_param,
			exposure_mask
		);

		composite.bind(
			context,
			runtime.runtime,
			runtime.composite,
			curr_frame.auto_exposure->exposure_result_buffer
		);
	}

	std::expected<void, Error> Runtime::run(
		const vk::raii::CommandBuffer& command_buffer,
		const struct Pipeline& pipeline,
		const struct PipelineBinding& binding,
		const graphics::AttachmentView& swapchain,
		const std::function<std::expected<void, Error>(const vk::raii::CommandBuffer&)>& final_overlay
	) noexcept
	{
		// Link external image (swapchain)
		if (const auto result = runtime.link_external(this->swapchain.image, swapchain); !result)
			return result.error().forward("Link swapchain failed");

		// Begin render
		if (const auto result = runtime.begin_render(command_buffer, true); !result)
			return result.error().forward("Begin render failed");

		// Indirect
		pipeline.indirect.compute(command_buffer, binding.indirect);

		// Gbuffer
		if (const auto result = pipeline.gbuffer.render(command_buffer, runtime, binding.gbuffer); !result)
			return result.error().forward("Gbuffer pass failed");

		// Downsample
		if (const auto result = pipeline.downsample.downsample(command_buffer, runtime, binding.downsample);
			!result)
			return result.error().forward("Downsample pass failed");

		// Motion vector
		if (const auto result =
				pipeline.motion_vector.compute(command_buffer, runtime, binding.motion_vector);
			!result)
			return result.error().forward("Motion vector failed");

		// Shadow
		if (const auto result = shadow.run(command_buffer, runtime, pipeline.shadow, binding.shadow); !result)
			return result.error().forward("Shadow pass failed");

		// Lighting pass
		const auto lighting_func = [&pipeline, &binding](const vk::raii::CommandBuffer& command_buffer)
			-> std::expected<void, Error> {
			if (const auto result = pipeline.direct_lighting.render(command_buffer, binding.direct_lighting);
				!result)
				return result.error().forward("Direct lighting failed");

			return {};
		};
		if (const auto result = lighting.run(command_buffer, runtime, extent, lighting_func); !result)
			return result.error().forward("Lighting pass failed");

		// Auto-exposure
		if (const auto result =
				pipeline.auto_exposure.compute(command_buffer, runtime, binding.auto_exposure);
			!result)
			return result.error().forward("Auto exposure pass failed");

		// Final pass (composite + overlay)
		const auto final_func =
			[&pipeline, &binding, &final_overlay](const vk::raii::CommandBuffer& command_buffer)
			-> std::expected<void, Error> {
			if (const auto result = pipeline.composite.render(command_buffer, binding.composite); !result)
				return result.error().forward("Composite pass failed");
			if (final_overlay != nullptr)
				if (const auto result = final_overlay(command_buffer); !result)
					return result.error().forward("Overlay rendering failed");

			return {};
		};
		if (const auto result = final.run(command_buffer, runtime, extent, final_func); !result)
			return result.error().forward("Final pass failed");

		// Finalize
		if (const auto result = runtime.finalize_render(command_buffer); !result)
			return result.error().forward("Finalize render failed");

		// Cycle runtime
		if (const auto result = runtime.cycle(); !result)
			return result.error().forward("Cycle runtime failed");

		return {};
	}
}
