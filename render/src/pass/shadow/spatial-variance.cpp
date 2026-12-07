module;

#include "common/lambda.hpp"
#include "shader/shadow/spatial-variance/compute.hpp"
#include "shader/shadow/spatial-variance/filter.hpp"

module render.pass.shadow;

namespace render::shadow
{
	std::expected<SpatialVariancePass, Error> SpatialVariancePass::create(
		const graphics::Context& context,
		graphics::RenderPlan& plan,
		const ShadowResource& resource,
		const HalfGbufferResource& gbuffer
	) noexcept
	{
		if (resource.half_extent != gbuffer.half_extent) [[unlikely]]
		{
			return Error(
				"Extent mismatch",
				std::format(
					"Expecting half gbuffer has extent of {}, but got {}",
					resource.half_extent,
					gbuffer.half_extent
				)
			);
		}

		constexpr auto READ = graphics::RenderImageUsage{
			.stage = vk::PipelineStageFlagBits2::eComputeShader,
			.access = vk::AccessFlagBits2::eShaderSampledRead,
			.layout = vk::ImageLayout::eShaderReadOnlyOptimal,
			.usage = vk::ImageUsageFlagBits::eSampled,
		};

		constexpr auto WRITE = graphics::RenderImageUsage{
			.stage = vk::PipelineStageFlagBits2::eComputeShader,
			.access = vk::AccessFlagBits2::eShaderStorageWrite,
			.layout = vk::ImageLayout::eGeneral,
			.usage = vk::ImageUsageFlagBits::eStorage,
		};

		const std::vector compute_desc = {
			gbuffer.depth.use(READ),
			gbuffer.geom_normal.use(READ),
			resource.init_sample.use(READ),
			resource.spatial_mean.use(WRITE),
			resource.spatial_stddev.use(WRITE),
		};

		const std::vector filter_desc = {
			gbuffer.depth.use(READ),
			gbuffer.geom_normal.use(READ),
			resource.spatial_stddev.use(READ),
			resource.filtered_spatial_stddev.use(WRITE),
		};

		const auto compute_pass =
			plan.add_pass(context, {.name = "Shadow.SpatialVariance.Compute", .usages = compute_desc});
		const auto filter_pass =
			plan.add_pass(context, {.name = "Shadow.SpatialVariance.Filter", .usages = filter_desc});

		if (!compute_pass) return compute_pass.error().forward("Create compute pass failed");
		if (!filter_pass) return filter_pass.error().forward("create filter pass failed");

		return SpatialVariancePass{
			.compute_pass = *compute_pass,
			.filter_pass = *filter_pass,
			.full_extent = resource.full_extent,
			.half_extent = resource.half_extent,
			.sample = resource.init_sample,
			.stddev = resource.spatial_stddev,
			.mean = resource.spatial_mean,
			.filtered_stddev = resource.filtered_spatial_stddev,
			.depth = gbuffer.depth,
			.normal = gbuffer.geom_normal,
		};
	}

	std::expected<SpatialVariancePipeline, Error> SpatialVariancePipeline::create(
		const graphics::Context& context
	) noexcept
	{
		/*===== Descriptor Set Layout =====*/

		auto compute_set_layout_result =
			graphics::trivset::Layout<SpatialVarianceComputeInput>::create(context);
		if (!compute_set_layout_result)
			return compute_set_layout_result.error().forward("Create compute descriptor set layout failed");
		auto compute_set_layout = std::move(*compute_set_layout_result);

		auto filter_set_layout_result =
			graphics::trivset::Layout<SpatialVarianceFilterInput>::create(context);
		if (!filter_set_layout_result)
			return filter_set_layout_result.error().forward("Create filter descriptor set layout failed");
		auto filter_set_layout = std::move(*filter_set_layout_result);

		/*===== Pipeline Layout =====*/

		auto compute_pipeline_result =
			ComputePipeline::create(context, compute_set_layout, shader::shadow::spatial_variance::compute);
		auto filter_pipeline_result =
			FilterPipeline::create(context, filter_set_layout, shader::shadow::spatial_variance::filter);

		auto compute_pipeline = std::move(*compute_pipeline_result);
		auto filter_pipeline = std::move(*filter_pipeline_result);

		/*===== Sampler =====*/

		auto sampler_result = context.device.createSampler(
			graphics::SamplerFilter::Nearest
			+ vk::SamplerAddressMode::eClampToEdge
			+ graphics::SamplerUnnormalized
		);
		if (!sampler_result) return Error::from(sampler_result);
		auto sampler = std::move(*sampler_result);

		return SpatialVariancePipeline(
			std::move(compute_set_layout),
			std::move(compute_pipeline),
			std::move(filter_set_layout),
			std::move(filter_pipeline),
			std::move(sampler)
		);
	}

	std::expected<std::vector<SpatialVariancePipelineBinding>, Error>
	SpatialVariancePipeline::create_bindings(const graphics::Context& context, uint32_t count) const noexcept
	{
		auto compute_sets_result = compute_set_layout.create_sets(context, count);
		if (!compute_sets_result)
			return compute_sets_result.error().forward("Create compute descriptor sets failed");
		auto compute_sets = std::move(*compute_sets_result);

		auto filter_sets_result = filter_set_layout.create_sets(context, count);
		if (!filter_sets_result)
			return filter_sets_result.error().forward("Create filter descriptor sets failed");
		auto filter_sets = std::move(*filter_sets_result);

		return std::views::zip_transform(
				   CTOR_LAMBDA(SpatialVariancePipelineBinding),
				   std::views::as_rvalue(compute_sets),
				   std::views::as_rvalue(filter_sets),
				   std::views::repeat(*sampler, count)
			   )
			| std::ranges::to<std::vector>();
	}

	std::expected<void, Error> SpatialVariancePipeline::generate(
		const vk::raii::CommandBuffer& command_buffer,
		graphics::RenderRuntime& runtime,
		const SpatialVariancePipelineBinding& binding
	) const noexcept
	{
		if (!binding.has_value()) [[unlikely]]
			return Error("Empty resource in binding");

		if (const auto result = runtime.begin_pass(command_buffer, binding->compute_pass); !result)
			return result.error().forward("Begin pass failed");

		compute_pipeline.dispatch(
			command_buffer,
			binding.compute_set,
			{
				.half = binding->half_extent,
				.full = binding->full_extent,
			},
			glm::u32vec3(binding->half_extent, 1)
		);

		if (const auto result = runtime.begin_pass(command_buffer, binding->filter_pass); !result)
			return result.error().forward("Begin pass failed");

		filter_pipeline.dispatch(
			command_buffer,
			binding.filter_set,
			{.half = binding->half_extent, .full = binding->full_extent},
			glm::u32vec3(binding->half_extent, 1)
		);

		return {};
	}

	void SpatialVariancePipelineBinding::bind(
		const graphics::Context& context,
		const graphics::RenderRuntime& runtime,
		const SpatialVariancePass& pass,
		graphics::ElementBufferRef<Camera> camera
	) noexcept
	{
		using graphics::trivset::operator+;

		const auto compute_input = SpatialVarianceComputeInput{
			.input_tex = runtime[pass.sample] + sampler,
			.mean_tex = runtime[pass.mean],
			.stddev_tex = runtime[pass.stddev],
			.depth_tex = runtime[pass.depth] + sampler,
			.normal_tex = runtime[pass.normal] + sampler,
			.camera = camera,
		};

		const auto filter_input = SpatialVarianceFilterInput{
			.input_stddev_tex = runtime[pass.stddev] + sampler,
			.output_stddev_tex = runtime[pass.filtered_stddev],
			.depth_tex = runtime[pass.depth] + sampler,
			.normal_tex = runtime[pass.normal] + sampler,
			.camera = camera,
		};

		compute_set.update(context, compute_input);
		filter_set.update(context, filter_input);

		resource = Resource{
			.compute_pass = pass.compute_pass,
			.filter_pass = pass.filter_pass,
			.half_extent = pass.half_extent,
			.full_extent = pass.full_extent,
		};
	}
}
