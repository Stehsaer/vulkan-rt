module;

#include "shader/shadow/temporal-denoise.hpp"
#include "common/lambda.hpp"

module render.pass.shadow;

namespace render::shadow
{
	std::expected<TemporalDenoisePass, Error> TemporalDenoisePass::create(
		const graphics::Context& context,
		graphics::RenderPlan& plan,
		const ShadowResource& resource,
		const MotionVectorResource& motion_vector
	) noexcept
	{
		if (resource.half_extent != motion_vector.half_extent) [[unlikely]]
		{
			return Error(
				"Extent mismatch",
				std::format(
					"Expecting motion vector has extent of {}, but got {}",
					resource.half_extent,
					motion_vector.half_extent
				)
			);
		}

		constexpr auto WRITE = graphics::RenderImageUsage{
			.stage = vk::PipelineStageFlagBits2::eComputeShader,
			.access = vk::AccessFlagBits2::eShaderStorageWrite,
			.layout = vk::ImageLayout::eGeneral,
			.usage = vk::ImageUsageFlagBits::eStorage,
		};

		constexpr auto READ = graphics::RenderImageUsage{
			.stage = vk::PipelineStageFlagBits2::eComputeShader,
			.access = vk::AccessFlagBits2::eShaderSampledRead,
			.layout = vk::ImageLayout::eShaderReadOnlyOptimal,
			.usage = vk::ImageUsageFlagBits::eSampled,
		};

		constexpr auto READ_PREV = graphics::RenderImageUsage{
			.stage = vk::PipelineStageFlagBits2::eComputeShader,
			.access = vk::AccessFlagBits2::eShaderSampledRead,
			.layout = vk::ImageLayout::eShaderReadOnlyOptimal,
			.usage = vk::ImageUsageFlagBits::eSampled,
			.prev_frame = true,
		};

		const std::vector desc = {
			resource.history.use(WRITE),
			resource.denoise.front().use(WRITE),
			resource.history.use(READ_PREV),
			resource.init_sample.use(READ),
			resource.spatial_mean.use(READ),
			resource.filtered_spatial_stddev.use(READ),
			motion_vector.attachment.use(READ),
		};

		const auto pass = plan.add_pass(context, {.name = "Shadow.TemporalDenoise", .usages = desc});
		if (!pass) return pass.error().forward("Create pass failed");

		return TemporalDenoisePass{
			.handle = *pass,
			.full_extent = resource.full_extent,
			.half_extent = resource.half_extent,

			.history = resource.history,
			.sample = resource.init_sample,
			.mean = resource.spatial_mean,
			.stddev = resource.filtered_spatial_stddev,
			.motion_vector = motion_vector.attachment,
			.denoise = resource.denoise.front(),
		};
	}

	std::expected<TemporalDenoisePipeline, Error> TemporalDenoisePipeline::create(
		const graphics::Context& context
	) noexcept
	{
		auto set_layout_result = graphics::trivset::Layout<TemporalDenoiseInput>::create(context);
		if (!set_layout_result)
			return set_layout_result.error().forward("Create descriptor set layout failed");
		auto set_layout = std::move(*set_layout_result);

		auto pipeline_result = Pipeline::create(context, set_layout, shader::shadow::temporal_denoise);
		if (!pipeline_result) return pipeline_result.error().forward("Create pipeline failed");
		auto pipeline = std::move(*pipeline_result);

		auto sampler_result = context.device.createSampler(
			graphics::SamplerFilter::Nearest
			+ vk::SamplerAddressMode::eClampToEdge
			+ graphics::SamplerUnnormalized
		);
		if (!sampler_result) return Error::from(sampler_result);
		auto sampler = std::move(*sampler_result);

		return TemporalDenoisePipeline(std::move(set_layout), std::move(pipeline), std::move(sampler));
	}

	std::expected<std::vector<TemporalDenoisePipelineBinding>, Error>
	TemporalDenoisePipeline::create_bindings(const graphics::Context& context, uint32_t count) const noexcept
	{
		auto sets_result = set_layout.create_sets(context, count);
		if (!sets_result) return sets_result.error().forward("Create descriptor sets failed");
		auto sets = std::move(*sets_result);

		return std::views::zip_transform(
				   CTOR_LAMBDA(TemporalDenoisePipelineBinding),
				   std::views::as_rvalue(sets),
				   std::views::repeat(*sampler, count)
			   )
			| std::ranges::to<std::vector>();
	}

	std::expected<void, Error> TemporalDenoisePipeline::denoise(
		const vk::raii::CommandBuffer& command_buffer,
		graphics::RenderRuntime& runtime,
		const class TemporalDenoisePipelineBinding& binding
	) const noexcept
	{
		if (!binding.has_value()) [[unlikely]]
			return Error("Empty resource in binding");

		if (const auto result = runtime.begin_pass(command_buffer, binding->pass); !result)
			return result.error().forward("Begin pass failed");

		pipeline.dispatch(
			command_buffer,
			*binding.set,
			binding->half_extent,
			glm::u32vec3(binding->half_extent, 1)
		);

		return {};
	}

	void TemporalDenoisePipelineBinding::bind(
		const graphics::Context& context,
		const graphics::RenderRuntime& runtime,
		const TemporalDenoisePass& pass
	) noexcept
	{
		using graphics::trivset::operator+;

		const auto input = TemporalDenoiseInput{
			.prev_history_tex = runtime[graphics::prev_frame, pass.history] + sampler,
			.curr_shadow_tex = runtime[pass.sample] + sampler,
			.mean_tex = runtime[pass.mean] + sampler,
			.stddev_tex = runtime[pass.stddev] + sampler,
			.motion_vector_tex = runtime[pass.motion_vector] + sampler,
			.denoise_tex = runtime[pass.denoise],
			.curr_history_tex = runtime[pass.history],
		};

		set.update(context, input);

		resource = Resource{.pass = pass.handle, .half_extent = pass.half_extent};
	}
}
