module;

#include <meshoptimizer.h>
#include <mikktspace.h>

module model;

import util.array;

namespace model
{
	std::array<NormalOnlyVertex, 3> MinimumVertex::construct_normal(
		const std::array<MinimumVertex, 3>& triangle
	) noexcept
	{
		const auto edge1 = triangle[1].position - triangle[0].position;
		const auto edge2 = triangle[2].position - triangle[0].position;
		auto normal = glm::normalize(glm::cross(edge1, edge2));

		if (glm::any(glm::isinf(normal)) || glm::any(glm::isnan(normal))) [[unlikely]]
			normal = glm::vec3(0.0f);

		return triangle | ::util::map_array([&normal](const auto& vertex) {
				   return NormalOnlyVertex{
					   .position = vertex.position,
					   .texcoord = vertex.texcoord,
					   .normal = normal,
				   };
			   });
	}

	std::array<FullVertex, 3> NormalOnlyVertex::construct_tangent(
		const std::array<NormalOnlyVertex, 3>& triangle
	) noexcept
	{
		const glm::mat2x3 pos_delta(
			triangle[1].position - triangle[0].position,
			triangle[2].position - triangle[0].position
		);

		const glm::mat2 texcoord_delta(
			triangle[1].texcoord - triangle[0].texcoord,
			triangle[2].texcoord - triangle[0].texcoord
		);
		const glm::mat2 texcoord_delta_inv = glm::inverse(texcoord_delta);
		const glm::mat2x3 tangent_mat = pos_delta * texcoord_delta_inv;

		const glm::vec3 tangent = glm::normalize(tangent_mat[0]);
		const glm::vec3 bitangent = glm::normalize(tangent_mat[1]);
		const glm::vec3 normal = triangle[0].normal;

		const glm::vec3 right_handed_bitangent = glm::cross(normal, tangent);
		const float handedness = glm::dot(right_handed_bitangent, bitangent) < 0.0f ? 1.0f : -1.0f;

		glm::vec4 encoded_tangent = glm::vec4(tangent, handedness);

		if (glm::any(glm::isinf(tangent)) || glm::any(glm::isnan(tangent))) [[unlikely]]
		{
			encoded_tangent = glm::vec4(
				glm::cross(
					triangle[0].normal,
					triangle[0].normal.y > 0.8 ? glm::vec3(1.0, 0.0, 0.0) : glm::vec3(0.0, 1.0, 0.0)
				),
				-1.0
			);
		}

		return triangle | ::util::map_array([&encoded_tangent](const auto& vertex) {
				   return FullVertex{
					   .position = vertex.position,
					   .texcoord = vertex.texcoord,
					   .normal = vertex.normal,
					   .tangent = encoded_tangent,
				   };
			   });
	}

	std::expected<std::vector<NormalOnlyVertex>, Error> MinimumVertex::construct_normal(
		std::span<const MinimumVertex> vertices
	) noexcept
	{
		if (vertices.size() % 3 != 0) [[unlikely]]
		{
			return Error(
				"Invalid vertex input",
				std::format("Expecting vertex count to be a multiple of 3, got {}", vertices.size())
			);
		}

		std::vector<NormalOnlyVertex> result;
		result.reserve(vertices.size());

		for (const auto i : std::views::iota(0zu, vertices.size() / 3))
		{
			const auto& [tri0, tri1, tri2] =
				std::tie(vertices[i * 3], vertices[i * 3 + 1], vertices[i * 3 + 2]);

			const auto edge1 = tri1.position - tri0.position;
			const auto edge2 = tri2.position - tri0.position;
			auto normal = glm::normalize(glm::cross(edge1, edge2));

			if (glm::any(glm::isinf(normal)) || glm::any(glm::isnan(normal))) [[unlikely]]
				normal = glm::vec3(0.0f);

			result.emplace_back(NormalOnlyVertex::from(tri0, normal));
			result.emplace_back(NormalOnlyVertex::from(tri1, normal));
			result.emplace_back(NormalOnlyVertex::from(tri2, normal));
		}

		return result;
	}

	std::expected<std::vector<FullVertex>, Error> Vertex<VertexType::NormalOnly>::construct_tangent(
		std::span<const NormalOnlyVertex> vertices
	) noexcept
	{
		if (vertices.size() % 3 != 0) [[unlikely]]
		{
			return Error(
				"Invalid vertex input",
				std::format("Expecting vertex count to be a multiple of 3, got {}", vertices.size())
			);
		}

		if (vertices.size() > std::numeric_limits<int>::max()) [[unlikely]]
		{
			return Error(
				"Too many vertices",
				std::format(
					"This function isn't designed to handle this many vertices ({} > 2^31-1, wtf?)",
					vertices.size()
				)
			);
		}

		std::vector<FullVertex> result(
			std::from_range,
			vertices | std::views::transform([](const auto& v) { return FullVertex::from(v, {}); })
		);

		struct Context
		{
			std::span<FullVertex> full_vertex;
		};

		constexpr auto get_num_faces = [](const SMikkTSpaceContext* mikkt_context) -> int {
			const auto& context = *reinterpret_cast<Context*>(mikkt_context->m_pUserData);
			return context.full_vertex.size() / 3;
		};

		constexpr auto get_num_vertices_of_face = [](const SMikkTSpaceContext*, const int) -> int {
			return 3;
		};

		static constexpr auto get_position =
			[](const SMikkTSpaceContext* mikkt_context,
			   float position_out[],
			   const int face_idx,
			   const int vert_idx) {
				const auto& context = *reinterpret_cast<Context*>(mikkt_context->m_pUserData);
				const auto pos = context.full_vertex[face_idx * 3 + vert_idx].position;
				position_out[0] = pos.x;
				position_out[1] = pos.y;
				position_out[2] = pos.z;
			};

		static constexpr auto get_normal =
			[](const SMikkTSpaceContext* mikkt_context,
			   float normal_out[],
			   const int face_idx,
			   const int vert_idx) {
				const auto& context = *reinterpret_cast<Context*>(mikkt_context->m_pUserData);
				const auto normal = context.full_vertex[face_idx * 3 + vert_idx].normal;
				normal_out[0] = normal.x;
				normal_out[1] = normal.y;
				normal_out[2] = normal.z;
			};

		static constexpr auto get_texcoord =
			[](const SMikkTSpaceContext* mikkt_context,
			   float texcoord_out[],
			   const int face_idx,
			   const int vert_idx) {
				const auto& context = *reinterpret_cast<Context*>(mikkt_context->m_pUserData);
				const auto texcoord = context.full_vertex[face_idx * 3 + vert_idx].texcoord;
				texcoord_out[0] = texcoord.x;
				texcoord_out[1] = texcoord.y;
			};

		static constexpr auto set_tangent =
			[](const SMikkTSpaceContext* mikkt_context,
			   const float tangent[],
			   float sign,
			   const int face_idx,
			   const int vert_idx) {
				const auto& context = *reinterpret_cast<Context*>(mikkt_context->m_pUserData);
				context.full_vertex[face_idx * 3 + vert_idx]
					.tangent = {tangent[0], tangent[1], tangent[2], -sign};
			};

		auto interface = SMikkTSpaceInterface{
			.m_getNumFaces = get_num_faces,
			.m_getNumVerticesOfFace = get_num_vertices_of_face,
			.m_getPosition = get_position,
			.m_getNormal = get_normal,
			.m_getTexCoord = get_texcoord,
			.m_setTSpaceBasic = set_tangent,
			.m_setTSpace = nullptr,  // Unused
		};
		auto context = Context{.full_vertex = result};
		const auto mikkt_context = SMikkTSpaceContext{.m_pInterface = &interface, .m_pUserData = &context};
		const auto mikkt_result = genTangSpaceDefault(&mikkt_context);

		if (mikkt_result == 0) [[unlikely]]
			return Error("Generate tangent failed", "MikkTSpace failed due to unknown reason");

		return result;
	}

	// Optimize using meshoptimizer
	[[nodiscard]]
	static std::tuple<std::vector<FullVertex>, std::vector<uint32_t>> optimize(
		std::span<const FullVertex> vertices,
		std::span<const uint32_t> indices
	) noexcept
	{
		std::vector<uint32_t> remap(indices.size());
		const auto vertex_count = meshopt_generateVertexRemap(
			remap.data(),
			indices.data(),
			indices.size(),
			vertices.data(),
			vertices.size(),
			sizeof(FullVertex)
		);

		std::vector<uint32_t> new_indices(indices.size());
		std::vector<FullVertex> new_vertices(vertex_count);

		meshopt_remapIndexBuffer(new_indices.data(), indices.data(), indices.size(), remap.data());
		meshopt_remapVertexBuffer(
			new_vertices.data(),
			vertices.data(),
			vertices.size(),
			sizeof(FullVertex),
			remap.data()
		);

		meshopt_optimizeVertexCache(new_indices.data(), new_indices.data(), new_indices.size(), vertex_count);
		meshopt_optimizeVertexFetch(
			new_vertices.data(),
			new_indices.data(),
			new_indices.size(),
			new_vertices.data(),
			vertex_count,
			sizeof(FullVertex)
		);

		return {std::move(new_vertices), std::move(new_indices)};
	}

	std::expected<Geometry, Error> Geometry::create(
		std::span<const FullVertex> vertices,
		std::span<const uint32_t> indices
	) noexcept
	{
		if (vertices.empty()) return Error("Invalid primitive with no vertices");
		if (indices.empty()) return Error("Invalid primitive with no indices");
		if (indices.size() % 3 != 0)
			return Error(
				"Invalid primitive with non-triangle indices",
				std::format("Index count: {}", indices.size())
			);

		const auto vertex_count = vertices.size();
		for (const auto [index, vertex_index] : std::views::enumerate(indices))
		{
			if (vertex_index >= vertex_count)
				return Error(
					"Invalid primitive with out-of-bounds index",
					std::format(
						"(index_buffer[{}] = {}) >= (vertex_buffer.size() = {})",
						index,
						vertex_index,
						vertex_count
					)
				);
		}

		auto [opt_vertices, opt_indices] = optimize(vertices, indices);

		const auto min_bound =
			std::ranges::fold_left_first(
				opt_vertices | std::views::transform(&FullVertex::position),
				[](const auto& a, const auto& b) { return glm::min(a, b); }
			).value_or(glm::vec3(0.0f));

		const auto max_bound =
			std::ranges::fold_left_first(
				opt_vertices | std::views::transform(&FullVertex::position),
				[](const auto& a, const auto& b) { return glm::max(a, b); }
			).value_or(glm::vec3(0.0f));

		return Geometry(std::move(opt_vertices), std::move(opt_indices), min_bound, max_bound);
	}
}

namespace model::util
{
	std::expected<std::vector<uint32_t>, Error> expand_triangle_strip(
		std::span<const uint32_t> indices
	) noexcept
	{
		if (indices.size() < 3)
			return Error(
				"Invalid triangle strip with less than 3 indices",
				std::format("Index count: {}", indices.size())
			);

		const auto triangle_count = indices.size() - 2;

		return std::views::iota(0zu, triangle_count)
			| std::views::transform([&indices](size_t i) {
				   const auto i0 = indices[i];
				   const auto i1 = indices[i + 1 + (i % 2)];
				   const auto i2 = indices[i + 2 - (i % 2)];
				   return std::to_array({i0, i1, i2});
			   })
			| std::views::join
			| std::ranges::to<std::vector>();
	}

	std::expected<std::vector<uint32_t>, Error> expand_triangle_fan(
		std::span<const uint32_t> indices
	) noexcept
	{
		if (indices.size() < 3)
			return Error(
				"Invalid triangle fan with less than 3 indices",
				std::format("Index count: {}", indices.size())
			);

		const auto triangle_count = indices.size() - 2;

		return std::views::iota(0zu, triangle_count)
			| std::views::transform([&indices](size_t i) {
				   const auto i0 = indices[i + 1];
				   const auto i1 = indices[i + 2];
				   const auto i2 = indices[0];
				   return std::to_array({i0, i1, i2});
			   })
			| std::views::join
			| std::ranges::to<std::vector>();
	}
}
