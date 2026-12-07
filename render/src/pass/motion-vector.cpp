module;

#include "shader/motion-vector.hpp"
#include "common/lambda.hpp"

module render.pass.motion_vector;

namespace render
{
	std::expected<MotionVectorResource, Error> MotionVectorResource::create(
		const graphics::Context& context,
		graphics::RenderPlan& plan,
		glm::u32vec2 full_extent
	) noexcept
	{
		const auto half_extent = (full_extent + 1_u32) / 2_u32;

		auto result =
			plan.add_attachment(context, {.name = "MotionVector", .size = half_extent, .format = FORMAT});
		if (!result) return result.error().forward("Create image failed");

		return MotionVectorResource{
			.full_extent = full_extent,
			.half_extent = half_extent,
			.attachment = *result,
		};
	}

	std::expected<MotionVectorPass, Error> MotionVectorPass::create(
		const graphics::Context& context,
		graphics::RenderPlan& plan,
		const HalfGbufferResource& half_gbuffer,
		glm::u32vec2 full_extent
	) noexcept
	{
		using namespace graphics;

		if (full_extent != half_gbuffer.full_extent) [[unlikely]]
		{
			return Error(
				"Extent mismatch",
				std::format(
					"Expecting gbuffer has extent of {}, got {}",
					full_extent,
					half_gbuffer.full_extent
				)
			);
		}

		const auto resource_result = MotionVectorResource::create(context, plan, full_extent);
		if (!resource_result) return resource_result.error().forward("Create motion vector resource failed");
		const auto resource = *resource_result;

		const std::vector desc = {
			half_gbuffer.depth.use({
				.stage = vk::PipelineStageFlagBits2::eComputeShader,
				.access = vk::AccessFlagBits2::eShaderRead,
				.layout = vk::ImageLayout::eShaderReadOnlyOptimal,
				.usage = vk::ImageUsageFlagBits::eSampled,
			}),
			half_gbuffer.depth.use({
				.stage = vk::PipelineStageFlagBits2::eComputeShader,
				.access = vk::AccessFlagBits2::eShaderRead,
				.layout = vk::ImageLayout::eShaderReadOnlyOptimal,
				.usage = vk::ImageUsageFlagBits::eSampled,
				.prev_frame = true,
			}),
			resource.attachment.use({
				.stage = vk::PipelineStageFlagBits2::eComputeShader,
				.access = vk::AccessFlagBits2::eShaderStorageWrite,
				.layout = vk::ImageLayout::eGeneral,
				.usage = vk::ImageUsageFlagBits::eStorage,
			}),
		};

		const auto pass_result = plan.add_pass(context, {.name = "MotionVector", .usages = desc});
		if (!pass_result) return pass_result.error().forward("Create motion vector pass failed");
		const auto pass = *pass_result;

		return MotionVectorPass(resource, pass, half_gbuffer.depth.view);
	}

	std::expected<MotionVectorPipeline, Error> MotionVectorPipeline::create(
		const graphics::Context& context
	) noexcept
	{
		auto set_layout_result = graphics::trivset::Layout<MotionVectorInput>::create(context);
		if (!set_layout_result)
			return set_layout_result.error().forward("Create descriptor set layout failed");
		auto set_layout = std::move(*set_layout_result);

		auto pipeline_result = Pipeline::create(context, set_layout, shader::motion_vector);
		if (!pipeline_result) return pipeline_result.error().forward("Create pipeline failed");
		auto pipeline = std::move(*pipeline_result);

		auto sampler_result = context.device.createSampler(
			graphics::SamplerFilter::LinearMipmapNearest
			+ vk::SamplerAddressMode::eClampToEdge
			+ graphics::SamplerUnnormalized
		);
		if (!sampler_result) return Error::from(sampler_result);
		auto sampler = std::move(*sampler_result);

		return MotionVectorPipeline(std::move(set_layout), std::move(pipeline), std::move(sampler));
	}

	std::expected<std::vector<MotionVectorPipelineBinding>, Error> MotionVectorPipeline::create_bindings(
		const graphics::Context& context,
		uint32_t count
	) const noexcept
	{
		auto sets_result = set_layout.create_sets(context, count);
		if (!sets_result) return sets_result.error().forward("Create descriptor sets failed");
		auto sets = std::move(*sets_result);

		return std::views::zip_transform(
				   CTOR_LAMBDA(MotionVectorPipelineBinding),
				   std::views::as_rvalue(sets),
				   std::views::repeat(*sampler, count)
			   )
			| std::ranges::to<std::vector>();
	}

	std::expected<void, Error> MotionVectorPipeline::compute(
		const vk::raii::CommandBuffer& command_buffer,
		graphics::RenderRuntime& resource,
		const class MotionVectorPipelineBinding& binding
	) const noexcept
	{
		if (!binding.has_value()) [[unlikely]]
			return Error("Empty resource in binding");

		if (const auto result = resource.begin_pass(command_buffer, binding->pass_id); !result) [[unlikely]]
			return result.error().forward("Begin motion vector pass failed");

		pipeline.dispatch(
			command_buffer,
			binding.set,
			PushConstant{.half_size = binding->half_size, .full_size = binding->full_size},
			glm::u32vec3(binding->half_size, 1)
		);

		return {};
	}

	void MotionVectorPipelineBinding::bind(
		const graphics::Context& context,
		const graphics::RenderRuntime& resource,
		const MotionVectorPass& pass,
		graphics::ElementBufferRef<Camera> camera
	) noexcept
	{
		using namespace graphics::trivset;

		const auto input = MotionVectorInput{
			.depth_tex = resource[pass.half_depth] + sampler,
			.prev_depth_tex = resource[graphics::prev_frame, pass.half_depth] + sampler,
			.motion_vector_tex = resource[pass.attachment.view],
			.camera = camera,
		};

		set.update(context, input);

		this->resource = Resource{
			.full_size = pass.full_extent,
			.half_size = pass.half_extent,
			.pass_id = pass.id,
		};
	}
}
