module;

#include <coro/task.hpp>
#include <coro/thread_pool.hpp>
#include <fastgltf/types.hpp>

module model.gltf:mesh;

import common;
import container.async;
import model;
import std;

import :asset;

namespace model::gltf
{
	[[nodiscard]]
	std::expected<Geometry, Error> parse_geometry(
		Asset& asset,
		const fastgltf::Primitive& primitive
	) noexcept;

	[[nodiscard]]
	coro::task<std::expected<Primitive, Error>> parse_primitive(
		coro::thread_pool& thread_pool,
		::util::Progress& progress,
		Asset& asset,
		const fastgltf::Primitive& primitive
	) noexcept;

	[[nodiscard]]
	coro::task<std::expected<Mesh, Error>> parse_mesh(
		coro::thread_pool& thread_pool,
		::util::Progress& progress,
		Asset& asset,
		const fastgltf::Mesh& mesh
	) noexcept;

	// Note: computationally heavy
	[[nodiscard]]
	coro::task<std::expected<std::vector<Mesh>, Error>> parse_meshes(
		coro::thread_pool& thread_pool,
		::util::Progress& progress,
		Asset& asset
	) noexcept;
}
