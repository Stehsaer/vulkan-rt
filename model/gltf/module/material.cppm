module;

#include <fastgltf/types.hpp>

module model.gltf:material;

import common;
import model;
import std;

import :asset;

namespace model::gltf
{
	[[nodiscard]]
	Material parse_material(const fastgltf::Material& material) noexcept;

	[[nodiscard]]
	std::expected<MaterialList, Error> parse_materials(Asset& asset, std::vector<Texture> textures) noexcept;
}
