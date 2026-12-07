module render.model;

import :impl.blas;

namespace render
{
	std::expected<BlasList, Error> BlasList::create(
		const graphics::Context& context,
		const MeshList& mesh_list,
		const MaterialList& material_list
	) noexcept
	{
		if (!context.feature.raytracing)
			return Error("Missing raytracing feature", "BLAS requires raytracing feature to be enabled");

		return create_blas(context, mesh_list, material_list)
			.and_then(std::bind(build_blas, std::cref(context), std::placeholders::_1))
			.transform([](BuildBlasResult result) { return BlasList(std::move(result.blas_list)); });
	}
}
