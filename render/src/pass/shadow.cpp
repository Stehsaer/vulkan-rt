module;
#include <common/lambda.hpp>
module render.pass.shadow;

namespace render
{
	std::expected<ShadowPass, Error> ShadowPass::create(
		const graphics::Context& context,
		graphics::RenderPlan& plan,
		const HalfGbufferResource& half_gbuffer,
		const GbufferResource& gbuffer,
		const MotionVectorResource& motion_vector,
		glm::u32vec2 extent,
		uint32_t denoise_pass_count
	) noexcept
	{
		auto resource_result = ShadowResource::create(context, plan, extent, denoise_pass_count);
		if (!resource_result) return resource_result.error().forward("Create resource failed");
		auto resource = std::move(*resource_result);

		const auto trace = shadow::TracePass::create(context, plan, resource, half_gbuffer);
		const auto spatial_variance =
			shadow::SpatialVariancePass::create(context, plan, resource, half_gbuffer);
		const auto temporal_denoise =
			shadow::TemporalDenoisePass::create(context, plan, resource, motion_vector);
		auto spatial_denoise = shadow::SpatialDenoisePass::create(context, plan, resource, half_gbuffer);
		const auto upsample = shadow::UpsamplePass::create(context, plan, resource, gbuffer);

		if (!trace) return trace.error().forward("Create trace pass failed");
		if (!spatial_variance) return spatial_variance.error().forward("Create spatial variance pass failed");
		if (!temporal_denoise) return temporal_denoise.error().forward("Create temporal denoise pass failed");
		if (!spatial_denoise) return spatial_denoise.error().forward("Create spatial denoise pass failed");
		if (!upsample) return upsample.error().forward("Create upsample pass failed");

		return ShadowPass(
			std::move(resource),
			*trace,
			*spatial_variance,
			*temporal_denoise,
			std::move(*spatial_denoise),
			*upsample
		);
	}

	std::expected<void, Error> ShadowPass::run(
		const vk::raii::CommandBuffer& command_buffer,
		graphics::RenderRuntime& runtime,
		const ShadowPipeline& pipeline,
		const ShadowPipelineBinding& binding
	) const noexcept
	{
		if (const auto result = pipeline.trace.trace(command_buffer, runtime, binding.trace); !result)
			return result.error().forward("Trace pipeline failed");

		if (const auto result =
				pipeline.spatial_variance.generate(command_buffer, runtime, binding.spatial_variance);
			!result)
			return result.error().forward("Spatial variance pipeline failed");

		if (const auto result =
				pipeline.temporal_denoise.denoise(command_buffer, runtime, binding.temporal_denoise);
			!result)
			return result.error().forward("Temporal denoise pipeline failed");

		if (const auto result =
				pipeline.spatial_denoise.denoise(command_buffer, runtime, binding.spatial_denoise);
			!result)
			return result.error().forward("Spatial denoise pipeline failed");

		if (const auto result = pipeline.upsample.upsample(command_buffer, runtime, binding.upsample);
			!result)
			return result.error().forward("Upsample pipeline failed");

		return {};
	}

	std::expected<ShadowPipeline, Error> ShadowPipeline::create(
		const graphics::Context& context,
		const MaterialLayout& material_layout,
		const RaytraceResourceLayout& raytrace_layout
	) noexcept
	{
		auto trace = shadow::TracePipeline::create(context, material_layout, raytrace_layout);
		auto spatial_variance = shadow::SpatialVariancePipeline::create(context);
		auto temporal_denoise = shadow::TemporalDenoisePipeline::create(context);
		auto spatial_denoise = shadow::SpatialDenoisePipeline::create(context);
		auto upsample = shadow::UpsamplePipeline::create(context);

		if (!trace) return trace.error().forward("Create trace pipeline failed");
		if (!spatial_variance)
			return spatial_variance.error().forward("Create spatial variance pipeline failed");
		if (!temporal_denoise)
			return temporal_denoise.error().forward("Create temporal denoise pipeline failed");
		if (!spatial_denoise)
			return spatial_denoise.error().forward("Create spatial denoise pipeline failed");
		if (!upsample) return upsample.error().forward("Create upsample pipeline failed");

		return ShadowPipeline(
			std::move(*trace),
			std::move(*spatial_variance),
			std::move(*temporal_denoise),
			std::move(*spatial_denoise),
			std::move(*upsample)
		);
	}

	std::expected<std::vector<class ShadowPipelineBinding>, Error> ShadowPipeline::create_bindings(
		const graphics::Context& context,
		uint32_t count,
		uint32_t denoise_pass_count
	) const noexcept
	{
		auto trace = this->trace.create_bindings(context, count);
		auto spatial_variance = this->spatial_variance.create_bindings(context, count);
		auto temporal_denoise = this->temporal_denoise.create_bindings(context, count);
		auto spatial_denoise = this->spatial_denoise.create_bindings(context, count, denoise_pass_count);
		auto upsample = this->upsample.create_bindings(context, count);

		if (!trace) return trace.error().forward("Create trace pipeline binding failed");
		if (!spatial_variance)
			return spatial_variance.error().forward("Create spatial variance pipeline binding failed");
		if (!temporal_denoise)
			return temporal_denoise.error().forward("Create temporal denoise pipeline binding failed");
		if (!spatial_denoise)
			return spatial_denoise.error().forward("Create spatial denoise pipeline binding failed");
		if (!upsample) return upsample.error().forward("Create upsample pipeline binding failed");

		return std::views::zip_transform(
				   CTOR_LAMBDA(ShadowPipelineBinding),
				   std::views::as_rvalue(*trace),
				   std::views::as_rvalue(*spatial_variance),
				   std::views::as_rvalue(*temporal_denoise),
				   std::views::as_rvalue(*spatial_denoise),
				   std::views::as_rvalue(*upsample)
			   )
			| std::ranges::to<std::vector>();
	}

	void ShadowPipelineBinding::bind(
		const graphics::Context& context,
		const graphics::RenderRuntime& runtime,
		const ShadowPass& pass,
		const MaterialList& material_list,
		const Tlas& tlas,
		const RaytraceResource& raytrace_resource,
		graphics::ElementBufferRef<Camera> camera,
		graphics::ElementBufferRef<DirectLight> direct_light,
		const graphics::Noise3D& noise_tex,
		uint32_t frame_index
	) noexcept
	{
		trace.bind(
			context,
			runtime,
			material_list,
			tlas,
			raytrace_resource,
			pass.trace,
			camera,
			direct_light,
			noise_tex,
			frame_index
		);

		spatial_variance.bind(context, runtime, pass.spatial_variance, camera);
		temporal_denoise.bind(context, runtime, pass.temporal_denoise);
		spatial_denoise.bind(context, runtime, camera, pass.spatial_denoise);
		upsample.bind(context, runtime, pass.upsample, camera);
	}
}
