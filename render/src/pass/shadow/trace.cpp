module;

#include "shader/shadow/trace.hpp"
#include "common/lambda.hpp"

module render.pass.shadow;

import graphics.command_runner;
import graphics.shader;
import graphics.trace;
import util.align;
import util.span;

namespace render::shadow
{
	std::expected<TracePass, Error> TracePass::create(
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

		const std::vector usage = {
			resource.init_sample.use({
				.stage = vk::PipelineStageFlagBits2::eRayTracingShaderKHR,
				.access = vk::AccessFlagBits2::eShaderStorageWrite,
				.layout = vk::ImageLayout::eGeneral,
				.usage = vk::ImageUsageFlagBits::eStorage,
			}),
			gbuffer.depth.use({
				.stage = vk::PipelineStageFlagBits2::eRayTracingShaderKHR,
				.access = vk::AccessFlagBits2::eShaderSampledRead,
				.layout = vk::ImageLayout::eShaderReadOnlyOptimal,
				.usage = vk::ImageUsageFlagBits::eSampled,
			}),
		};

		const auto pass = plan.add_pass(context, {.name = "Shadow.Trace", .usages = usage});
		if (!pass) return pass.error().forward("Create pass failed");

		return TracePass{
			.handle = *pass,
			.full_extent = resource.full_extent,
			.half_extent = resource.half_extent,
			.depth = gbuffer.depth,
			.output = resource.init_sample,
		};
	}

	std::expected<vk::raii::PipelineLayout, Error> TracePipeline::create_pipeline_layout(
		const graphics::Context& context,
		vk::DescriptorSetLayout material_layout,
		vk::DescriptorSetLayout mesh_resource_layout,
		vk::DescriptorSetLayout input_layout
	) noexcept
	{
		const auto layout_list = std::to_array({
			material_layout,
			mesh_resource_layout,
			input_layout,
		});

		const auto push_constant_range = vk::PushConstantRange{
			.stageFlags = vk::ShaderStageFlagBits::eRaygenKHR,
			.offset = 0,
			.size = sizeof(PushConstant),
		};

		const auto create_info =
			vk::PipelineLayoutCreateInfo()
				.setSetLayouts(layout_list)
				.setPushConstantRanges(push_constant_range);

		auto layout_result = context.device.createPipelineLayout(create_info);
		if (!layout_result) return Error::from(layout_result);

		return std::move(*layout_result);
	}

	namespace
	{
		constexpr auto SHADER_GROUP_HANDLE_SIZE = 32_u32;
		constexpr auto MAX_RECURSION_DEPTH = 4_u32;

		using ShaderGroupHandle = std::array<std::byte, SHADER_GROUP_HANDLE_SIZE>;

		enum class StageIndex : uint32_t
		{
			Raygen = 0,
			Miss,
			Anyhit,
		};

		enum class GroupIndex : uint32_t
		{
			Raygen = 0,
			Miss,
			Hit,
			GroupCount,
		};

		std::expected<vk::PhysicalDeviceRayTracingPipelinePropertiesKHR, Error> check_feature(
			const graphics::Context& context
		) noexcept
		{
			if (!context.feature.raytracing) return Error("Missing required 'raytracing' feature");

			const auto properties =
				context.phy_device
					.getProperties2<
						vk::PhysicalDeviceProperties2,
						vk::PhysicalDeviceRayTracingPipelinePropertiesKHR
					>()
					.get<vk::PhysicalDeviceRayTracingPipelinePropertiesKHR>();

			/* HANDLE SIZE CHECK
			 * Vulkan specification mandates handle size to be 32. Reject all non-compliant devices.
			 * See Section 56.1 "Limit Requirements" in vulkan spec 1.4.352
			 */

			if (properties.shaderGroupHandleSize != 32)
				return Error(
					"Non standard-compliant device found",
					std::format(
						"Vulkan spec mandates shaderGroupHandleSize to be 32, but got {}",
						properties.shaderGroupHandleSize
					)
				);

			if (properties.maxRayRecursionDepth < MAX_RECURSION_DEPTH)
			{
				return Error(
					"Physical device doesn't meet minimum requirements for raytracing pipeline",
					std::format(
						"Required minimum max recursion depth not met, requires {}, got {}",
						MAX_RECURSION_DEPTH,
						properties.maxRayRecursionDepth
					),
					graphics::trace_phy_device(context.phy_device)
				);
			}

			return properties;
		}

		std::expected<vk::raii::Pipeline, Error> create_pipeline(
			const graphics::Context& context,
			vk::PipelineLayout layout
		) noexcept
		{
			/*===== Shaders =====*/

			static constexpr auto RAYGEN_NAME = "raygen_main";
			static constexpr auto ANYHIT_NAME = "anyhit_main";
			static constexpr auto MISS_NAME = "miss_main";

			auto shader_result = graphics::create_shader(context.device, shader::shadow::trace);
			if (!shader_result) return shader_result.error().forward("Create shader module failed");
			auto shader = std::move(*shader_result);

			const auto raygen_stage = vk::PipelineShaderStageCreateInfo{
				.stage = vk::ShaderStageFlagBits::eRaygenKHR,
				.module = shader,
				.pName = RAYGEN_NAME,
			};

			const auto anyhit_stage = vk::PipelineShaderStageCreateInfo{
				.stage = vk::ShaderStageFlagBits::eAnyHitKHR,
				.module = shader,
				.pName = ANYHIT_NAME,
			};

			const auto miss_stage = vk::PipelineShaderStageCreateInfo{
				.stage = vk::ShaderStageFlagBits::eMissKHR,
				.module = shader,
				.pName = MISS_NAME,
			};

			const auto stages = std::to_array({
				raygen_stage,
				miss_stage,
				anyhit_stage,
			});

			/*===== Shader Groups =====*/

			static constexpr auto raygen_group = vk::RayTracingShaderGroupCreateInfoKHR{
				.type = vk::RayTracingShaderGroupTypeKHR::eGeneral,
				.generalShader = std::to_underlying(StageIndex::Raygen),
			};

			static constexpr auto miss_group = vk::RayTracingShaderGroupCreateInfoKHR{
				.type = vk::RayTracingShaderGroupTypeKHR::eGeneral,
				.generalShader = std::to_underlying(StageIndex::Miss),
			};

			static constexpr auto hit_group = vk::RayTracingShaderGroupCreateInfoKHR{
				.type = vk::RayTracingShaderGroupTypeKHR::eTrianglesHitGroup,
				.closestHitShader = vk::ShaderUnusedKHR,
				.anyHitShader = std::to_underlying(StageIndex::Anyhit),
			};

			static constexpr auto shader_groups = std::to_array({
				raygen_group,
				miss_group,
				hit_group,
			});

			/*===== Create Pipeline =====*/

			static constexpr auto MAX_RECURSION_DEPTH = 4_u32;

			const auto pipeline_create_info =
				vk::RayTracingPipelineCreateInfoKHR()
					.setMaxPipelineRayRecursionDepth(MAX_RECURSION_DEPTH)
					.setGroups(shader_groups)
					.setLayout(layout)
					.setStages(stages);
			auto pipeline_result =
				context.device.createRayTracingPipelineKHR(nullptr, nullptr, pipeline_create_info);
			if (!pipeline_result) return Error::from(pipeline_result);
			auto pipeline = std::move(*pipeline_result);

			return pipeline;
		}
	}

	std::expected<TracePipeline, Error> TracePipeline::create(
		const graphics::Context& context,
		const MaterialLayout& material_layout,
		const RaytraceResourceLayout& raytrace_layout
	) noexcept
	{
		const auto check_result = check_feature(context);
		if (!check_result) return check_result.error();
		const auto properties = *check_result;

		/*===== Create Layouts =====*/

		auto input_layout_result = graphics::trivset::Layout<TraceInput>::create(context);
		if (!input_layout_result)
			return input_layout_result.error().forward("Create input descriptor set layout failed");
		auto input_layout = std::move(*input_layout_result);

		auto pipeline_layout_result = create_pipeline_layout(
			context,
			material_layout.layout,
			raytrace_layout->mesh_resource,
			input_layout
		);
		if (!pipeline_layout_result)
			return pipeline_layout_result.error().forward("Create pipeline layout failed");
		auto pipeline_layout = std::move(*pipeline_layout_result);

		/*===== Create Pipeline =====*/

		auto pipeline_result = create_pipeline(context, pipeline_layout);
		if (!pipeline_result) return pipeline_result.error();
		auto pipeline = std::move(*pipeline_result);

		/*===== Get Shader Group Handles =====*/

		auto shader_group_handles_result =
			(*context.device)
				.getRayTracingShaderGroupHandlesKHR<ShaderGroupHandle>(
					pipeline,
					0,
					std::to_underlying(GroupIndex::GroupCount),
					SHADER_GROUP_HANDLE_SIZE * std::to_underlying(GroupIndex::GroupCount),
					*context.device.getDispatcher()
				);
		if (!shader_group_handles_result) return Error::from(shader_group_handles_result);
		auto shader_group_handles = std::move(*shader_group_handles_result);

		/*===== Calculate and Create SBT Buffer =====*/

		// NOTE: Use conservative alignment that satisfy both requirement
		const uint32_t alignment = std::max({
			SHADER_GROUP_HANDLE_SIZE,
			properties.shaderGroupHandleAlignment,
			properties.shaderGroupBaseAlignment,
		});

		auto sbt_buffer_result = context.allocator.create_buffer(
			{
				// NOTE: additional `conservative_alignment` ensures enough room for alignment
				.size = alignment * (std::to_underlying(GroupIndex::GroupCount) + 1),
				.usage = vk::BufferUsageFlagBits::eShaderBindingTableKHR
					| vk::BufferUsageFlagBits::eShaderDeviceAddress
					| vk::BufferUsageFlagBits::eTransferDst,
			},
			graphics::MemoryUsage::GpuOnly
		);
		auto sbt_staging_buffer_result = context.allocator.create_buffer(
			{
				.size = alignment * std::to_underlying(GroupIndex::GroupCount),
				.usage = vk::BufferUsageFlagBits::eTransferSrc,
			},
			graphics::MemoryUsage::CpuToGpu
		);

		if (!sbt_buffer_result) return sbt_buffer_result.error().forward("Create SBT buffer failed");
		if (!sbt_staging_buffer_result)
			return sbt_staging_buffer_result.error().forward("Create SBT staging buffer failed");

		auto sbt_buffer = std::move(*sbt_buffer_result);
		auto sbt_staging_buffer = std::move(*sbt_staging_buffer_result);

		/*===== Build SBT Data =====*/

		auto sbt_data =
			std::vector<std::byte>(alignment * std::to_underlying(GroupIndex::GroupCount), std::byte(0));
		for (const auto [idx, handle] : std::views::enumerate(shader_group_handles))
			std::ranges::copy(handle, sbt_data.begin() + idx * alignment);
		if (const auto result = sbt_staging_buffer.upload(util::as_bytes(sbt_data), 0); !result)
			return result.error().forward("Save SBT data to staging buffer failed");

		/*===== Upload SBT Data =====*/

		const auto sbt_base_address = context.device.getBufferAddress({.buffer = sbt_buffer});
		const auto sbt_aligned_base_address = util::align_address(sbt_base_address, alignment);
		const auto sbt_start_offset = sbt_aligned_base_address - sbt_base_address;

		auto runner_result = graphics::CommandRunner::create(context);
		if (!runner_result) return runner_result.error().forward("Create command runner failed");
		auto runner = std::move(*runner_result);

		const auto run_result = runner.run(
			context,
			[&sbt_staging_buffer, &sbt_buffer, sbt_start_offset, alignment](
				const vk::raii::CommandBuffer& command_buffer
			) {
				const auto region = vk::BufferCopy2{
					.srcOffset = 0,
					.dstOffset = sbt_start_offset,
					.size = alignment * std::to_underlying(GroupIndex::GroupCount),
				};

				command_buffer.copyBuffer2(
					vk::CopyBufferInfo2()
						.setSrcBuffer(sbt_staging_buffer)
						.setDstBuffer(sbt_buffer)
						.setRegions(region)
				);

				const auto post_transfer_barrier = vk::BufferMemoryBarrier2{
					.srcStageMask = vk::PipelineStageFlagBits2::eTransfer,
					.srcAccessMask = vk::AccessFlagBits2::eMemoryWrite,
					.dstStageMask = vk::PipelineStageFlagBits2::eRayTracingShaderKHR,
					.dstAccessMask = vk::AccessFlagBits2::eMemoryRead,
					.srcQueueFamilyIndex = vk::QueueFamilyIgnored,
					.dstQueueFamilyIndex = vk::QueueFamilyIgnored,
					.buffer = sbt_buffer,
					.offset = 0,
					.size = vk::WholeSize,
				};

				command_buffer.pipelineBarrier2(
					vk::DependencyInfo().setBufferMemoryBarriers(post_transfer_barrier)
				);
			}
		);
		if (!run_result) return run_result.error().forward("Upload SBT data failed");

		const auto raygen_region = vk::StridedDeviceAddressRegionKHR{
			.deviceAddress = sbt_aligned_base_address + std::to_underlying(GroupIndex::Raygen) * alignment,
			.stride = alignment,
			.size = alignment,
		};

		const auto miss_region = vk::StridedDeviceAddressRegionKHR{
			.deviceAddress = sbt_aligned_base_address + std::to_underlying(GroupIndex::Miss) * alignment,
			.stride = alignment,
			.size = alignment,
		};

		const auto hit_region = vk::StridedDeviceAddressRegionKHR{
			.deviceAddress = sbt_aligned_base_address + std::to_underlying(GroupIndex::Hit) * alignment,
			.stride = alignment,
			.size = alignment,
		};

		/*===== Sampler =====*/

		auto sampler_result = context.device.createSampler(
			graphics::SamplerFilter::LinearMipmapNearest
			+ vk::SamplerAddressMode::eClampToEdge
			+ graphics::SamplerUnnormalized
		);
		if (!sampler_result) return Error::from(sampler_result);
		auto sampler = std::move(*sampler_result);

		/*===== Finish =====*/

		return TracePipeline(
			std::move(input_layout),
			std::move(pipeline_layout),
			std::move(pipeline),
			std::move(sbt_buffer),
			raygen_region,
			miss_region,
			hit_region,
			std::move(sampler)
		);
	}

	std::expected<std::vector<TracePipelineBinding>, Error> TracePipeline::create_bindings(
		const graphics::Context& context,
		uint32_t count
	) const noexcept
	{
		auto sets_result = input_layout.create_sets(context, count);
		if (!sets_result) return sets_result.error().forward("Create descriptor sets failed");
		auto sets = std::move(*sets_result);

		return std::views::zip_transform(
				   CTOR_LAMBDA(TracePipelineBinding),
				   std::views::as_rvalue(sets),
				   std::views::repeat(*sampler, count)
			   )
			| std::ranges::to<std::vector>();
	}

	std::expected<void, Error> TracePipeline::trace(
		const vk::raii::CommandBuffer& command_buffer,
		graphics::RenderRuntime& runtime,
		const TracePipelineBinding& binding
	) const noexcept
	{
		if (!binding.has_value()) [[unlikely]]
			return Error("Empty resource in binding");

		if (const auto result = runtime.begin_pass(command_buffer, binding->pass); !result)
			return result.error().forward("Begin pass failed");

		command_buffer.bindPipeline(vk::PipelineBindPoint::eRayTracingKHR, pipeline);
		command_buffer.bindDescriptorSets(
			vk::PipelineBindPoint::eRayTracingKHR,
			pipeline_layout,
			0,
			{binding->material_set, binding->raytrace_res_set, binding.input_set},
			{}
		);
		command_buffer.pushConstants<PushConstant>(
			pipeline_layout,
			vk::ShaderStageFlagBits::eRaygenKHR,
			0,
			PushConstant{
				.full_size = binding->full_extent,
				.frame_index = binding->frame_index,
				.noise_size = binding->noise_size,
			}
		);

		command_buffer.traceRaysKHR(
			raygen_region,
			miss_region,
			hitgroup_region,
			{
				.deviceAddress = hitgroup_region.deviceAddress + hitgroup_region.size,
				.stride = 0,
				.size = 0,
			},
			binding->half_extent.x,
			binding->half_extent.y,
			1
		);

		return {};
	}

	void TracePipelineBinding::bind(
		const graphics::Context& context,
		const graphics::RenderRuntime& runtime,
		const MaterialList& material,
		const Tlas& tlas,
		const RaytraceResource& raytrace_res,
		const TracePass& pass,
		graphics::ElementBufferRef<Camera> camera,
		graphics::ElementBufferRef<DirectLight> direct_light,
		const graphics::Noise3D& noise_tex,
		uint32_t frame_index
	) noexcept
	{
		using graphics::trivset::operator+;

		const auto input = TraceInput{
			.tlas = static_cast<vk::AccelerationStructureKHR>(tlas),
			.direct_light = direct_light,
			.camera = camera,
			.depth_tex = runtime[pass.depth] + sampler,
			.noise_tex = noise_tex.view + sampler,
			.shadow_tex = runtime[pass.output],
		};

		input_set.update(context, input);

		resource = Resource{
			.pass = pass.handle,
			.full_extent = pass.full_extent,
			.half_extent = pass.half_extent,
			.noise_size = noise_tex.size,
			.frame_index = frame_index,
			.material_set = material.get_descriptor_set(),
			.raytrace_res_set = raytrace_res->mesh_resource,
		};
	}
}
