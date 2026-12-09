module;

#include "shader/gbuffer.hpp"
#include "common/lambda.hpp"

module render.pass.gbuffer;

import container.linked_struct;
import graphics.shader;
import render.util.constant;
import render.util.per_render_state;
import util.array;

namespace render
{
	std::expected<GbufferResource, Error> GbufferResource::create(
		const graphics::Context& context,
		graphics::RenderPlan& plan,
		glm::u32vec2 extent
	) noexcept
	{
		const auto albedo =
			plan.add_attachment(context, {.name = "Gbuffer.Albedo", .size = extent, .format = ALBEDO_FORMAT});
		const auto normal =
			plan.add_attachment(context, {.name = "Gbuffer.Normal", .size = extent, .format = NORMAL_FORMAT});
		const auto geom_normal = plan.add_attachment(
			context,
			{.name = "Gbuffer.GeomNormal", .size = extent, .format = NORMAL_FORMAT}
		);
		const auto smooth_normal = plan.add_attachment(
			context,
			{.name = "Gbuffer.SmoothNormal", .size = extent, .format = NORMAL_FORMAT}
		);
		const auto pbr =
			plan.add_attachment(context, {.name = "Gbuffer.PBR", .size = extent, .format = PBR_FORMAT});
		const auto depth =
			plan.add_attachment(context, {.name = "Gbuffer.Depth", .size = extent, .format = DEPTH_FORMAT});

		if (!albedo) return albedo.error().forward("Add albedo target failed");
		if (!normal) return normal.error().forward("Add normal target failed");
		if (!geom_normal) return geom_normal.error().forward("Add geom_normal target failed");
		if (!smooth_normal) return smooth_normal.error().forward("Add smooth_normal target failed");
		if (!pbr) return pbr.error().forward("Add pbr target failed");
		if (!depth) return depth.error().forward("Add depth target failed");

		return GbufferResource{
			.extent = extent,
			.albedo = *albedo,
			.normal = *normal,
			.geom_normal = *geom_normal,
			.smooth_normal = *smooth_normal,
			.pbr = *pbr,
			.depth = *depth,
		};
	}

	std::expected<GbufferPass, Error> GbufferPass::create(
		const graphics::Context& context,
		graphics::RenderPlan& plan,
		const LuminanceResource& luminance,
		glm::u32vec2 extent
	) noexcept
	{
		using namespace graphics;

		if (extent != luminance.extent) [[unlikely]]
		{
			return Error(
				"Extent mismatch",
				std::format("Expecting luminance to have extent {}, got {}", extent, luminance.extent)
			);
		}

		const auto resource_result = GbufferResource::create(context, plan, extent);
		if (!resource_result) return resource_result.error().forward("Create gbuffer attachments failed");
		const auto resource = *resource_result;

		std::vector<graphics::RenderImageViewUsage> usage;
		for (
			const auto attachment : {
				resource.albedo,
				resource.normal,
				resource.geom_normal,
				resource.smooth_normal,
				resource.pbr,
				luminance.attachment,
			}
		)
		{
			usage.emplace_back(attachment.use({
				.stage = vk::PipelineStageFlagBits2::eColorAttachmentOutput,
				.access = vk::AccessFlagBits2::eColorAttachmentWrite,
				.layout = vk::ImageLayout::eColorAttachmentOptimal,
				.usage = vk::ImageUsageFlagBits::eColorAttachment,
			}));
		}

		usage.emplace_back(resource.depth.use({
			.stage = vk::PipelineStageFlagBits2::eEarlyFragmentTests
				| vk::PipelineStageFlagBits2::eLateFragmentTests,
			.access = vk::AccessFlagBits2::eDepthStencilAttachmentRead
				| vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
			.layout = vk::ImageLayout::eDepthAttachmentOptimal,
			.usage = vk::ImageUsageFlagBits::eDepthStencilAttachment,
		}));

		const auto pass_result = plan.add_pass(context, {.name = "Gbuffer", .usages = usage});
		if (!pass_result) return pass_result.error().forward("Create gbuffer pass failed");
		const auto pass_id = *pass_result;

		return GbufferPass(resource, pass_id, luminance.attachment.view);
	}

	namespace
	{
		std::expected<vk::raii::PipelineLayout, Error> create_pipeline_layout(
			const graphics::Context& context,
			vk::DescriptorSetLayout material_descriptor_set_layout,
			vk::DescriptorSetLayout data_descriptor_set_layout
		) noexcept
		{
			const auto set_layouts = std::to_array<const vk::DescriptorSetLayout>({
				material_descriptor_set_layout,
				data_descriptor_set_layout,
			});
			const auto create_info = vk::PipelineLayoutCreateInfo().setSetLayouts(set_layouts);

			auto layout_result = context.device.createPipelineLayout(create_info);
			if (!layout_result) return Error::from(layout_result);
			return std::move(*layout_result);
		}

		constexpr auto get_vertex_input_attribute_descs() noexcept
		{
			constexpr auto vertex_position_attr_desc = vk::VertexInputAttributeDescription{
				.location = 0,
				.binding = 0,
				.format = vk::Format::eR32G32B32Sfloat,
				.offset = offsetof(model::FullVertex, position),
			};

			constexpr auto vertex_texcoord_attr_desc = vk::VertexInputAttributeDescription{
				.location = 1,
				.binding = 0,
				.format = vk::Format::eR32G32Sfloat,
				.offset = offsetof(model::FullVertex, texcoord),
			};

			constexpr auto vertex_normal_attr_desc = vk::VertexInputAttributeDescription{
				.location = 2,
				.binding = 0,
				.format = vk::Format::eR32G32B32Sfloat,
				.offset = offsetof(model::FullVertex, normal),
			};

			constexpr auto vertex_tangent_attr_desc = vk::VertexInputAttributeDescription{
				.location = 3,
				.binding = 0,
				.format = vk::Format::eR32G32B32A32Sfloat,
				.offset = offsetof(model::FullVertex, tangent),
			};

			return std::to_array({
				vertex_position_attr_desc,
				vertex_texcoord_attr_desc,
				vertex_normal_attr_desc,
				vertex_tangent_attr_desc,
			});
		}
	}

	std::expected<vk::raii::Pipeline, Error> GbufferPipeline::create_pipeline(
		const graphics::Context& context,
		vk::PipelineLayout pipeline_layout,
		vk::ShaderModule shader_module,
		bool alpha_mask_enabled,
		bool double_sided
	) noexcept
	{
		/*===== Shaders =====*/

		const auto spec_data = SpecializationConstant{
			.alpha_mask_enabled = alpha_mask_enabled ? vk::True : vk::False,
			.double_sided = double_sided ? vk::True : vk::False,
		};

		const auto alpha_mask_spec_entry = vk::SpecializationMapEntry{
			.constantID = 0,
			.offset = offsetof(SpecializationConstant, alpha_mask_enabled),
			.size = sizeof(vk::Bool32),
		};
		const auto double_sided_spec_entry = vk::SpecializationMapEntry{
			.constantID = 1,
			.offset = offsetof(SpecializationConstant, double_sided),
			.size = sizeof(vk::Bool32),
		};
		const auto spec_entries = std::to_array({
			alpha_mask_spec_entry,
			double_sided_spec_entry,
		});

		const auto specialization_info =
			vk::SpecializationInfo().setMapEntries(spec_entries).setData<SpecializationConstant>(spec_data);

		const auto vertex_shader_stage_create_info = vk::PipelineShaderStageCreateInfo{
			.stage = vk::ShaderStageFlagBits::eVertex,
			.module = shader_module,
			.pName = "main_vertex",
		};
		const auto fragment_shader_stage_create_info = vk::PipelineShaderStageCreateInfo{
			.stage = vk::ShaderStageFlagBits::eFragment,
			.module = shader_module,
			.pName = "main_fragment",
			.pSpecializationInfo = &specialization_info,
		};

		const auto shader_stage_create_infos = std::to_array({
			vertex_shader_stage_create_info,
			fragment_shader_stage_create_info,
		});

		/*===== Input =====*/

		constexpr auto vertex_input_binding_desc = vk::VertexInputBindingDescription{
			.binding = 0,
			.stride = sizeof(model::FullVertex),
			.inputRate = vk::VertexInputRate::eVertex,
		};

		constexpr auto vertex_input_attribute_descs = get_vertex_input_attribute_descs();

		const auto vertex_input_state_create_info =
			vk::PipelineVertexInputStateCreateInfo()
				.setVertexBindingDescriptions(vertex_input_binding_desc)
				.setVertexAttributeDescriptions(vertex_input_attribute_descs);

		/*===== Fixed Function =====*/

		const auto rasterization_info = vk::PipelineRasterizationStateCreateInfo{
			.cullMode = double_sided ? vk::CullModeFlagBits::eNone : vk::CullModeFlagBits::eBack,
			.lineWidth = 1.0,
		};

		constexpr auto depth_stencil_info = vk::PipelineDepthStencilStateCreateInfo{
			.depthTestEnable = vk::True,
			.depthWriteEnable = vk::True,
			.depthCompareOp = vk::CompareOp::eGreater,
			.depthBoundsTestEnable = vk::False,
			.stencilTestEnable = vk::False,
		};

		const auto attachment_blend_state = vk::PipelineColorBlendAttachmentState{
			.blendEnable = vk::False,
			.colorWriteMask = vk::ColorComponentFlagBits::eR
				| vk::ColorComponentFlagBits::eG
				| vk::ColorComponentFlagBits::eB
				| vk::ColorComponentFlagBits::eA,
		};
		const auto color_attachment_blend_states = std::to_array({
			attachment_blend_state,
			attachment_blend_state,
			attachment_blend_state,
			attachment_blend_state,
			attachment_blend_state,
			attachment_blend_state,
		});
		const auto color_blend_info =
			vk::PipelineColorBlendStateCreateInfo().setAttachments(color_attachment_blend_states);

		/*===== Output =====*/

		constexpr auto color_formats = std::to_array({
			GbufferResource::ALBEDO_FORMAT,  // Location 0
			GbufferResource::NORMAL_FORMAT,  // Location 1
			GbufferResource::NORMAL_FORMAT,  // Location 2
			GbufferResource::NORMAL_FORMAT,  // Location 3
			GbufferResource::PBR_FORMAT,     // Location 4
			LuminanceResource::FORMAT,       // Location 5
		});

		const auto pipeline_rendering_create_info =
			vk::PipelineRenderingCreateInfo()
				.setColorAttachmentFormats(color_formats)
				.setDepthAttachmentFormat(GbufferResource::DEPTH_FORMAT);

		/*===== Dynamic States =====*/

		const auto dynamic_state_info =
			vk::PipelineDynamicStateCreateInfo().setDynamicStates(constant::DYNAMIC_VIEWPORT_DYNSTATE);

		/*===== Pipeline Creation =====*/

		util::LinkedStruct<vk::GraphicsPipelineCreateInfo> pipeline_create_info =
			vk::GraphicsPipelineCreateInfo()
				.setStages(shader_stage_create_infos)
				.setPVertexInputState(&vertex_input_state_create_info)
				.setPInputAssemblyState(&constant::TRIANGLE_LIST_INPUT_ASSEMBLY_STATE)
				.setPRasterizationState(&rasterization_info)
				.setPMultisampleState(&constant::BASIC_MULTISAMPLE_STATE)
				.setPDepthStencilState(&depth_stencil_info)
				.setPColorBlendState(&color_blend_info)
				.setPViewportState(&constant::DYNAMIC_VIEWPORT_STATE)
				.setPDynamicState(&dynamic_state_info)
				.setLayout(pipeline_layout);
		pipeline_create_info.push(pipeline_rendering_create_info);

		auto pipeline_result = context.device.createGraphicsPipeline(nullptr, pipeline_create_info.get());
		if (!pipeline_result)
		{
			return Error::from(pipeline_result)
				.forward(
					"Create graphics pipeline failed",
					std::format("alpha_mask_enabled={}, double_sided={}", alpha_mask_enabled, double_sided)
				);
		}

		return std::move(*pipeline_result);
	}

	std::expected<GbufferPipeline, Error> GbufferPipeline::create(
		const graphics::Context& context,
		const render::MaterialLayout& material_layout
	) noexcept
	{
		auto shader_module_result = graphics::create_shader(context.device, shader::gbuffer);
		if (!shader_module_result)
			return shader_module_result.error().forward("Create primary shader module failed");
		auto shader_module = std::move(*shader_module_result);

		auto data_descriptor_set_layout_result =
			graphics::trivset::Layout<GbufferPipelineDataInput>::create(context);
		if (!data_descriptor_set_layout_result)
			return data_descriptor_set_layout_result.error().forward(
				"Create data descriptor set layout failed"
			);
		auto data_descriptor_set_layout = std::move(*data_descriptor_set_layout_result);

		auto pipeline_layout_result =
			create_pipeline_layout(context, material_layout.layout, data_descriptor_set_layout);
		if (!pipeline_layout_result)
			return pipeline_layout_result.error().forward("Create primary pipeline layout failed");
		auto pipeline_layout = std::move(*pipeline_layout_result);

		auto pipelines_result = PerRenderState<vk::raii::Pipeline>::from_ctor(
			[&](model::AlphaMode alpha_mode, bool double_sided) {
				return create_pipeline(
					context,
					pipeline_layout,
					shader_module,
					alpha_mode == model::AlphaMode::Mask,
					double_sided
				);
			}
		);
		if (!pipelines_result) return pipelines_result.error().forward("Create pipelines failed");
		auto pipelines = std::move(*pipelines_result);

		return GbufferPipeline{
			std::move(data_descriptor_set_layout),
			std::move(pipeline_layout),
			std::move(pipelines)
		};
	}

	std::expected<std::vector<GbufferPipelineBinding>, Error> GbufferPipeline::create_bindings(
		const graphics::Context& context,
		uint32_t count
	) const noexcept
	{
		/*
		 * NOTE: Each resource set contains 4 descriptor sets for each material variant
		 */

		static constexpr auto SETS_PER_RESOURCE_SET = 4;

		auto sets_result = data_descriptor_set_layout.create_sets(context, count * SETS_PER_RESOURCE_SET);
		if (!sets_result) return sets_result.error().forward("Create data descriptor sets failed");
		auto sets = std::move(*sets_result);

		return std::views::zip_transform(
				   CTOR_LAMBDA(GbufferPipelineBinding),
				   sets
					   | std::views::as_rvalue
					   | std::views::chunk(SETS_PER_RESOURCE_SET)
					   | std::views::transform([](auto&& chunk) {
							 auto data_sets =
								 PerRenderState<graphics::trivset::Set<GbufferPipelineDataInput>>{
									 .opaque_single_sided = std::move(chunk[0]),
									 .opaque_double_sided = std::move(chunk[1]),
									 .masked_single_sided = std::move(chunk[2]),
									 .masked_double_sided = std::move(chunk[3]),
								 };
							 return data_sets;
						 })
			   )
			| std::ranges::to<std::vector>();
	}

	std::expected<void, Error> GbufferPipeline::render(
		const vk::raii::CommandBuffer& command_buffer,
		graphics::RenderRuntime& resource,
		const GbufferPipelineBinding& binding
	) const noexcept
	{
		if (!binding.has_value()) [[unlikely]]
			return Error("Empty binding");

		if (const auto result = resource.begin_pass(command_buffer, binding->pass_id); !result) [[unlikely]]
			return result.error().forward("Begin pass failed");

		const auto rendering_rect = vk::Rect2D{
			.offset = vk::Offset2D{.x = 0, .y = 0},
			.extent = graphics::to<vk::Extent2D>(binding->extent),
		};

		const auto rendering_info =
			vk::RenderingInfo()
				.setRenderArea(rendering_rect)
				.setLayerCount(1)
				.setColorAttachments(binding->color_attachments)
				.setPDepthAttachment(&binding->depth_attachment);

		command_buffer.beginRendering(rendering_info);

		command_buffer.bindVertexBuffers(0, static_cast<vk::Buffer>(binding.resource->vertex_buffer), {0});
		command_buffer.bindIndexBuffer(binding.resource->index_buffer, 0, vk::IndexType::eUint32);

		command_buffer.setViewport(
			0,
			vk::Viewport{
				.x = 0.0f,
				.y = 0.0f,
				.width = static_cast<float>(binding->extent.x),
				.height = static_cast<float>(binding->extent.y),
				.minDepth = 0.0f,
				.maxDepth = 1.0f,
			}
		);
		command_buffer.setScissor(0, rendering_rect);

		for (
			const auto& [pipeline, data_descriptor_set, indirect_buffer] : std::views::zip(
				pipelines.all(),
				binding.data_descriptor_set.all(),
				binding.resource->indirect_buffers.all()
			)
		)
		{
			if (indirect_buffer.count() == 0) continue;

			command_buffer.bindPipeline(vk::PipelineBindPoint::eGraphics, *pipeline);

			command_buffer.bindDescriptorSets(
				vk::PipelineBindPoint::eGraphics,
				*pipeline_layout,
				0,
				{binding->material_descriptor_set, *data_descriptor_set},
				{}
			);

			command_buffer.drawIndexedIndirect(
				indirect_buffer,
				0,
				indirect_buffer.count(),
				sizeof(render::IndirectDrawcall)
			);
		}

		command_buffer.endRendering();

		return {};
	}

	void GbufferPipelineBinding::bind(
		const graphics::Context& context,
		const graphics::RenderRuntime& resource,
		const GbufferPass& pass,
		const Model& model,
		const HostDrawcallResource& host_drawcall,
		const IndirectResource& indirect_resource,
		graphics::ElementBufferRef<Camera> camera_param
	) noexcept
	{
		using namespace graphics::trivset;

		for (
			const auto& [data_set, indirect_buffer] :
			std::views::zip(data_descriptor_set.all(), indirect_resource.ref().all())
		)
		{
			const auto input = GbufferPipelineDataInput{
				.primitive_attr = model.mesh_list->primitive_attr_buffer,
				.indirect_buffer = slot::StorageBuffer(indirect_buffer, 0, indirect_buffer.size_vk()),
				.transform_buffer =
					slot::StorageBuffer(host_drawcall->transform, 0, host_drawcall->transform.size_vk()),
				.camera = camera_param,
			};

			data_set.update(context, input);
		}

		/*===== Store infos =====*/

		const auto color_attachments = std::to_array({
			pass.albedo.view,
			pass.normal.view,
			pass.geom_normal.view,
			pass.smooth_normal.view,
			pass.pbr.view,
			pass.luminance,
		});

		const auto color_attachment_infos =
			color_attachments | util::map_array([&resource](auto id) {
				return vk::RenderingAttachmentInfo{
					.imageView = resource[id],
					.imageLayout = vk::ImageLayout::eColorAttachmentOptimal,
					.loadOp = vk::AttachmentLoadOp::eClear,
					.storeOp = vk::AttachmentStoreOp::eStore,
					.clearValue = vk::ClearColorValue(0.0f, 0.0f, 0.0f, 1.0f),
				};
			});

		const auto depth_attachment_info = vk::RenderingAttachmentInfo{
			.imageView = resource[pass.depth.view],
			.imageLayout = vk::ImageLayout::eDepthStencilAttachmentOptimal,
			.loadOp = vk::AttachmentLoadOp::eClear,
			.storeOp = vk::AttachmentStoreOp::eStore,
			.clearValue = vk::ClearDepthStencilValue{.depth = 0.0f, .stencil = 0},
		};

		this->resource = Resource{
			.material_descriptor_set = model.material_list.get_descriptor_set(),

			.vertex_buffer = model.mesh_list->vertex_buffer,
			.index_buffer = model.mesh_list->index_buffer,
			.indirect_buffers = indirect_resource.ref(),

			.extent = pass.extent,
			.color_attachments = color_attachment_infos,
			.depth_attachment = depth_attachment_info,
			.pass_id = pass.id,
		};
	}
}
