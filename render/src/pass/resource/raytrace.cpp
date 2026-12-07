module render.pass.resource.raytrace;

namespace render
{
	std::expected<RaytraceResourceLayout, Error> RaytraceResourceLayout::create(
		const graphics::Context& context
	) noexcept
	{
		auto layout_result = graphics::trivset::Layout<MeshInput>::create(context);
		if (!layout_result) return layout_result.error().forward("Create layout failed");
		return RaytraceResourceLayout(std::move(*layout_result));
	}

	std::expected<RaytraceResource, Error> RaytraceResource::create(
		const graphics::Context& context,
		const RaytraceResourceLayout& layout,
		const Model& model
	) noexcept
	{
		/*===== Create descriptor set =====*/

		auto sets_result = layout.get_layout().create_sets(context, 1);
		if (!sets_result) return sets_result.error().forward("Create descriptor sets failed");
		auto set = std::move((*sets_result)[0]);

		/*===== Write descriptor set =====*/

		using namespace graphics::trivset;

		const auto input = RaytraceResourceLayout::MeshInput{
			.primitive_attr = slot::StorageBuffer(model.mesh_list->primitive_attr_buffer, 0, vk::WholeSize),
			.vertex_buffer = slot::StorageBuffer(model.mesh_list->vertex_buffer, 0, vk::WholeSize),
			.index_buffer = slot::StorageBuffer(model.mesh_list->index_buffer, 0, vk::WholeSize),
		};

		set.update(context, input);

		return RaytraceResource(std::move(set));
	}
}
