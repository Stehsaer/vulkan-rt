module;

#include "shader/downsample.hpp"
#include "common/lambda.hpp"

module render.pass.downsample;

namespace render
{
	std::expected<HalfGbufferResource, Error> HalfGbufferResource::create(
		const graphics::Context& context,
		graphics::RenderPlan& plan,
		glm::u32vec2 full_extent
	) noexcept
	{
		const auto half_extent = (full_extent + 1_u32) / 2_u32;

		const auto albedo = plan.add_attachment(
			context,
			{.name = "HalfGbuffer.Albedo", .size = half_extent, .format = ALBEDO_FORMAT}
		);
		const auto normal = plan.add_attachment(
			context,
			{.name = "HalfGbuffer.Normal", .size = half_extent, .format = NORMAL_FORMAT}
		);
		const auto geom_normal = plan.add_attachment(
			context,
			{.name = "HalfGbuffer.GeomNormal", .size = half_extent, .format = NORMAL_FORMAT}
		);
		const auto smooth_normal = plan.add_attachment(
			context,
			{.name = "HalfGbuffer.SmoothNormal", .size = half_extent, .format = NORMAL_FORMAT}
		);
		const auto pbr = plan.add_attachment(
			context,
			{.name = "HalfGbuffer.PBR", .size = half_extent, .format = PBR_FORMAT}
		);
		const auto depth = plan.add_attachment(
			context,
			{.name = "HalfGbuffer.Depth", .size = half_extent, .format = DEPTH_FORMAT}
		);

		if (!albedo) return albedo.error().forward("Add albedo target failed");
		if (!normal) return normal.error().forward("Add normal target failed");
		if (!geom_normal) return geom_normal.error().forward("Add geom_normal target failed");
		if (!smooth_normal) return smooth_normal.error().forward("Add smooth_normal target failed");
		if (!pbr) return pbr.error().forward("Add pbr target failed");
		if (!depth) return depth.error().forward("Add depth target failed");

		return HalfGbufferResource{
			.full_extent = full_extent,
			.half_extent = half_extent,
			.albedo = *albedo,
			.normal = *normal,
			.geom_normal = *geom_normal,
			.smooth_normal = *smooth_normal,
			.pbr = *pbr,
			.depth = *depth,
		};
	}

	std::expected<DownsamplePass, Error> DownsamplePass::create(
		const graphics::Context& context,
		graphics::RenderPlan& plan,
		const GbufferResource& gbuffer,
		glm::u32vec2 full_extent
	) noexcept
	{
		using namespace graphics;

		if (full_extent != gbuffer.extent) [[unlikely]]
		{
			return Error(
				"Extent mismatch",
				std::format(
					"Expecting gbuffer resource has extent of {}, got {}",
					full_extent,
					gbuffer.extent
				)
			);
		}

		const auto resource_result = HalfGbufferResource::create(context, plan, full_extent);
		if (!resource_result) return resource_result.error().forward("Create half-gbuffer resource failed");
		const auto resource = *resource_result;

		std::vector<graphics::RenderImageViewUsage> desc;

		for (
			const auto attachment : {
				gbuffer.albedo,
				gbuffer.normal,
				gbuffer.geom_normal,
				gbuffer.smooth_normal,
				gbuffer.pbr,
				gbuffer.depth,
			}
		)
		{
			desc.emplace_back(attachment.use({
				.stage = vk::PipelineStageFlagBits2::eComputeShader,
				.access = vk::AccessFlagBits2::eShaderSampledRead,
				.layout = vk::ImageLayout::eShaderReadOnlyOptimal,
				.usage = vk::ImageUsageFlagBits::eSampled,
			}));
		}

		for (
			const auto attachment : {
				resource.albedo,
				resource.normal,
				resource.geom_normal,
				resource.smooth_normal,
				resource.pbr,
				resource.depth,
			}
		)
		{
			desc.emplace_back(attachment.use({
				.stage = vk::PipelineStageFlagBits2::eComputeShader,
				.access = vk::AccessFlagBits2::eShaderStorageWrite,
				.layout = vk::ImageLayout::eGeneral,
				.usage = vk::ImageUsageFlagBits::eStorage,
			}));
		}

		const auto pass_result = plan.add_pass(context, {.name = "Downsample", .usages = desc});
		if (!pass_result) return pass_result.error().forward("Add downsample pass failed");
		const auto pass = *pass_result;

		return DownsamplePass(
			resource,
			pass,
			gbuffer.albedo.view,
			gbuffer.normal.view,
			gbuffer.geom_normal.view,
			gbuffer.smooth_normal.view,
			gbuffer.pbr.view,
			gbuffer.depth.view
		);
	}

	std::expected<DownsamplePipeline, Error> DownsamplePipeline::create(
		const graphics::Context& context
	) noexcept
	{
		auto descriptor_set_layout_result = graphics::trivset::Layout<DownsampleInput>::create(context);
		if (!descriptor_set_layout_result)
			return descriptor_set_layout_result.error().forward("Create descriptor set layout failed");
		auto descriptor_set_layout = std::move(*descriptor_set_layout_result);

		auto pipeline_result = Pipeline::create(context, descriptor_set_layout, shader::downsample);
		if (!pipeline_result) return pipeline_result.error().forward("Create downsample pipeline failed");
		auto pipeline = std::move(*pipeline_result);

		auto sampler_result = context.device.createSampler(
			graphics::SamplerFilter::Nearest
			+ vk::SamplerAddressMode::eClampToEdge
			+ graphics::SamplerUnnormalized
		);
		if (!sampler_result) return Error::from(sampler_result);
		auto sampler = std::move(*sampler_result);

		return DownsamplePipeline(std::move(descriptor_set_layout), std::move(pipeline), std::move(sampler));
	}

	std::expected<std::vector<DownsamplePipelineBinding>, Error> DownsamplePipeline::create_bindings(
		const graphics::Context& context,
		uint32_t count
	) const noexcept
	{
		auto sets_result = descriptor_set_layout.create_sets(context, count);
		if (!sets_result) return sets_result.error().forward("Create descriptor sets failed");
		auto sets = std::move(*sets_result);

		return std::vector(
			std::from_range,
			std::views::zip_transform(
				CTOR_LAMBDA(DownsamplePipelineBinding),
				std::views::as_rvalue(sets),
				std::views::repeat(static_cast<vk::Sampler>(texture_sampler))
			)
		);
	}

	std::expected<void, Error> DownsamplePipeline::downsample(
		const vk::raii::CommandBuffer& command_buffer,
		graphics::RenderRuntime& resource,
		const class DownsamplePipelineBinding& binding
	) const noexcept
	{
		if (!binding.has_value()) [[unlikely]]
			return Error("Empty resource in binding");

		if (const auto result = resource.begin_pass(command_buffer, binding->pass_id); !result) [[unlikely]]
			return result.error().forward("Begin downsample pass failed");

		pipeline.dispatch(
			command_buffer,
			*binding.descriptor_set,
			{binding->half_extent},
			glm::u32vec3(binding->half_extent, 1)
		);

		return {};
	}

	void DownsamplePipelineBinding::bind(
		const graphics::Context& context,
		const graphics::RenderRuntime& resource,
		const DownsamplePass& pass
	) noexcept
	{
		using namespace graphics::trivset;

		const auto input = DownsampleInput{
			.full_albedo_tex = resource[pass.full_albedo] + texture_sampler,
			.full_normal_tex = resource[pass.full_normal] + texture_sampler,
			.full_geom_normal_tex = resource[pass.full_geom_normal] + texture_sampler,
			.full_smooth_normal_tex = resource[pass.full_smooth_normal] + texture_sampler,
			.full_pbr_tex = resource[pass.full_pbr] + texture_sampler,
			.full_depth_tex = resource[pass.full_depth] + texture_sampler,

			.half_albedo_tex = resource[pass.albedo.view],
			.half_normal_tex = resource[pass.normal.view],
			.half_geom_normal_tex = resource[pass.geom_normal.view],
			.half_smooth_normal_tex = resource[pass.smooth_normal.view],
			.half_pbr_tex = resource[pass.pbr.view],
			.half_depth_tex = resource[pass.depth.view],
		};

		descriptor_set.update(context, input);

		this->resource = Resource{.half_extent = pass.half_extent, .pass_id = pass.id};
	}
}
