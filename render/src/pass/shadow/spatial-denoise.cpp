module;

#include "shader/shadow/spatial-denoise.hpp"
#include "common/lambda.hpp"

module render.pass.shadow;

namespace render::shadow
{
	std::expected<SpatialDenoisePass, Error> SpatialDenoisePass::create(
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

		std::vector<graphics::RenderPassHandle> passes;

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

		for (const auto [idx, pair] : resource.denoise | std::views::pairwise | std::views::enumerate)
		{
			const auto& [src, dst] = pair;

			const std::vector pass_desc = {
				src.use(READ),
				dst.use(WRITE),
				gbuffer.depth.use(READ),
				gbuffer.smooth_normal.use(READ),
			};

			const auto pass = plan.add_pass(
				context,
				{.name = std::format("Shadow.SpatialDenoise.{}", idx), .usages = pass_desc}
			);
			if (!pass) return pass.error().forward("Create pass failed");

			passes.emplace_back(*pass);
		}

		return SpatialDenoisePass{
			.passes = std::move(passes),
			.full_extent = resource.full_extent,
			.half_extent = resource.half_extent,
			.denoise = std::vector<graphics::RenderImageViewHandle>(std::from_range, resource.denoise),
			.depth = gbuffer.depth,
			.normal = gbuffer.smooth_normal,
		};
	}

	std::expected<SpatialDenoisePipeline, Error> SpatialDenoisePipeline::create(
		const graphics::Context& context
	) noexcept
	{
		/*===== Descriptor Set Layout =====*/

		auto input_layout_result = graphics::trivset::Layout<SpatialDenoiseInput>::create(context);
		if (!input_layout_result)
			return input_layout_result.error().forward("Create descriptor set layout failed");
		auto input_layout = std::move(*input_layout_result);

		/*===== Pipeline =====*/

		auto pipeline_result = Pipeline::create(context, input_layout, shader::shadow::spatial_denoise);
		if (!pipeline_result) return pipeline_result.error().forward("Create pipeline failed");
		auto pipeline = std::move(*pipeline_result);

		/*===== Sampler =====*/

		auto sampler_result = context.device.createSampler(
			graphics::SamplerFilter::Nearest
			+ vk::SamplerAddressMode::eClampToEdge
			+ graphics::SamplerUnnormalized
		);
		if (!sampler_result) return Error::from(sampler_result);
		auto sampler = std::move(*sampler_result);

		return SpatialDenoisePipeline(std::move(input_layout), std::move(pipeline), std::move(sampler));
	}

	std::expected<std::vector<SpatialDenoisePipelineBinding>, Error> SpatialDenoisePipeline::create_bindings(
		const graphics::Context& context,
		uint32_t set_count,
		uint32_t pass_count
	) const noexcept
	{
		auto sets_result = input_layout.create_sets(context, set_count * pass_count);
		if (!sets_result) return sets_result.error().forward("Create sets failed");

		return std::views::zip_transform(
				   CTOR_LAMBDA(SpatialDenoisePipelineBinding),
				   *sets_result
					   | std::views::as_rvalue
					   | std::views::chunk(pass_count)
					   | std::views::transform([](auto&& chunk) {
							 return std::vector(std::from_range, chunk);
						 }),
				   std::views::repeat(*sampler, set_count)
			   )
			| std::ranges::to<std::vector>();
	}

	std::expected<void, Error> SpatialDenoisePipeline::denoise(
		const vk::raii::CommandBuffer& command_buffer,
		graphics::RenderRuntime& runtime,
		const class SpatialDenoisePipelineBinding& binding
	) const noexcept
	{
		if (!binding.has_value()) [[unlikely]]
			return Error("Empty resource in binding");

		for (
			const auto [iter, pass, set] :
			std::views::zip(std::views::iota(0zu), binding->passes, binding.sets)
		)
		{
			if (const auto result = runtime.begin_pass(command_buffer, pass); !result)
				return Error(std::format("Begin pass {} failed", iter));

			pipeline.dispatch(
				command_buffer,
				*set,
				PushConstant{
					.half_size = binding->half_extent,
					.full_size = binding->full_extent,
					.stride = 1_u32 << iter,
				},
				glm::u32vec3(binding->half_extent, 1)
			);
		}

		return {};
	}

	void SpatialDenoisePipelineBinding::bind(
		const graphics::Context& context,
		const graphics::RenderRuntime& runtime,
		graphics::ElementBufferRef<Camera> camera,
		const SpatialDenoisePass& pass
	) noexcept
	{
		using namespace graphics::trivset;

		for (const auto [set, pair] : std::views::zip(sets, std::views::pairwise(pass.denoise)))
		{
			const auto [src, dst] = pair;

			const auto input = SpatialDenoiseInput{
				.input_tex = runtime[src] + sampler,
				.output_tex = runtime[dst],
				.depth_tex = runtime[pass.depth] + sampler,
				.normal_tex = runtime[pass.normal] + sampler,
				.camera = camera,
			};

			set.update(context, input);
		}

		pool->release();
		resource = Resource{
			.passes = std::pmr::vector<graphics::RenderPassHandle>(std::from_range, pass.passes, pool.get()),
			.half_extent = pass.half_extent,
			.full_extent = pass.full_extent,
		};
	}
}
