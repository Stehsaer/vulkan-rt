module;

#include "common/lambda.hpp"
#include "shader/shadow/upsample/gen.hpp"
#include "shader/shadow/upsample/mask.hpp"

module render.pass.shadow;

namespace render::shadow
{
	std::expected<UpsamplePass, Error> UpsamplePass::create(
		const graphics::Context& context,
		graphics::RenderPlan& plan,
		const ShadowResource& resource,
		const GbufferResource& gbuffer
	) noexcept
	{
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

		if (resource.full_extent != gbuffer.extent) [[unlikely]]
		{
			return Error(
				"Extent mismatch",
				std::format(
					"Expecting gbuffer has extent of {}, but got {}",
					resource.full_extent,
					gbuffer.extent
				)
			);
		}

		const std::vector mask_pass_desc = {
			gbuffer.depth.use(READ),
			gbuffer.geom_normal.use(READ),
			resource.upsample_bitmask.use(WRITE),
		};

		const std::vector gen_pass_desc = {
			resource.upsample_bitmask.use(READ),
			resource.denoise.back().use(READ),
			resource.full_shadow.use(WRITE),
		};

		const auto mask_pass =
			plan.add_pass(context, {.name = "Shadow.Upsample.Mask", .usages = mask_pass_desc});
		const auto gen_pass =
			plan.add_pass(context, {.name = "Shadow.Upsample.Gen", .usages = gen_pass_desc});

		if (!mask_pass) return mask_pass.error().forward("Create mask pass failed");
		if (!gen_pass) return gen_pass.error().forward("Create gen pass failed");

		return UpsamplePass{
			.mask_pass = *mask_pass,
			.gen_pass = *gen_pass,
			.full_extent = resource.full_extent,
			.half_extent = resource.half_extent,
			.full_depth = gbuffer.depth,
			.full_normal = gbuffer.geom_normal,
			.denoised_shadow = resource.denoise.back(),
			.mask = resource.upsample_bitmask,
			.full_shadow = resource.full_shadow,
		};
	}

	std::expected<UpsamplePipeline, Error> UpsamplePipeline::create(const graphics::Context& context) noexcept
	{
		auto mask_set_layout_result = graphics::trivset::Layout<UpsampleMaskInput>::create(context);
		if (!mask_set_layout_result)
			return mask_set_layout_result.error().forward("Create descriptor set layout for mask failed");
		auto mask_set_layout = std::move(*mask_set_layout_result);

		auto gen_set_layout_result = graphics::trivset::Layout<UpsampleGenInput>::create(context);
		if (!gen_set_layout_result)
			return gen_set_layout_result.error().forward("Create descriptor set layout for gen failed");
		auto gen_set_layout = std::move(*gen_set_layout_result);

		auto mask_pipeline_result =
			MaskPipeline::create(context, mask_set_layout, shader::shadow::upsample::mask);
		if (!mask_pipeline_result) return mask_pipeline_result.error().forward("Create mask pipeline failed");
		auto mask_pipeline = std::move(*mask_pipeline_result);

		auto gen_pipeline_result =
			GenPipeline::create(context, gen_set_layout, shader::shadow::upsample::gen);
		if (!gen_pipeline_result) return gen_pipeline_result.error().forward("Create gen pipeline failed");
		auto gen_pipeline = std::move(*gen_pipeline_result);

		auto sampler_result = context.device.createSampler(
			graphics::SamplerFilter::Nearest
			+ vk::SamplerAddressMode::eClampToEdge
			+ graphics::SamplerUnnormalized
		);
		if (!sampler_result) return Error::from(sampler_result);
		auto sampler = std::move(*sampler_result);

		return UpsamplePipeline(
			std::move(mask_set_layout),
			std::move(gen_set_layout),
			std::move(mask_pipeline),
			std::move(gen_pipeline),
			std::move(sampler)
		);
	}

	std::expected<std::vector<UpsamplePipelineBinding>, Error> UpsamplePipeline::create_bindings(
		const graphics::Context& context,
		uint32_t count
	) const noexcept
	{
		auto mask_sets_result = mask_set_layout.create_sets(context, count);
		auto gen_sets_result = gen_set_layout.create_sets(context, count);

		if (!mask_sets_result) return mask_sets_result.error().forward("Create mask sets failed");
		if (!gen_sets_result) return gen_sets_result.error().forward("Create gen sets failed");

		auto mask_sets = std::move(*mask_sets_result);
		auto gen_sets = std::move(*gen_sets_result);

		return std::views::zip_transform(
				   CTOR_LAMBDA(UpsamplePipelineBinding),
				   std::views::as_rvalue(mask_sets),
				   std::views::as_rvalue(gen_sets),
				   std::views::repeat(*sampler, count)
			   )
			| std::ranges::to<std::vector>();
	}

	std::expected<void, Error> UpsamplePipeline::upsample(
		const vk::raii::CommandBuffer& command_buffer,
		graphics::RenderRuntime& runtime,
		const UpsamplePipelineBinding& binding
	) const noexcept
	{
		if (!binding.has_value()) [[unlikely]]
			return Error("Empty resource in binding");

		const auto resolution = Resolution{
			.half = binding->half_extent,
			.full = binding->full_extent,
		};

		if (const auto result = runtime.begin_pass(command_buffer, binding->mask_pass); !result)
			return result.error().forward("Begin mask pass failed");

		mask_pipeline
			.dispatch(command_buffer, *binding.mask_set, resolution, glm::u32vec3(binding->half_extent, 1));

		if (const auto result = runtime.begin_pass(command_buffer, binding->gen_pass); !result)
			return result.error().forward("Begin gen pass failed");

		gen_pipeline
			.dispatch(command_buffer, *binding.gen_set, resolution, glm::u32vec3(binding->half_extent, 1));

		return {};
	}

	void UpsamplePipelineBinding::bind(
		const graphics::Context& context,
		const graphics::RenderRuntime& runtime,
		const UpsamplePass& pass,
		graphics::ElementBufferRef<Camera> camera
	) noexcept
	{
		using graphics::trivset::operator+;

		const auto mask_input = UpsampleMaskInput{
			.full_depth_tex = runtime[pass.full_depth] + sampler,
			.full_normal_tex = runtime[pass.full_normal] + sampler,
			.camera = camera,
			.visibility_mask = runtime[pass.mask],
		};

		const auto gen_input = UpsampleGenInput{
			.half_shadow = runtime[pass.denoised_shadow] + sampler,
			.full_shadow = runtime[pass.full_shadow],
			.visibility_mask = runtime[pass.mask] + sampler,
		};

		mask_set.update(context, mask_input);
		gen_set.update(context, gen_input);

		resource = Resource{
			.mask_pass = pass.mask_pass,
			.gen_pass = pass.gen_pass,
			.full_extent = pass.full_extent,
			.half_extent = pass.half_extent,
		};
	}
}
