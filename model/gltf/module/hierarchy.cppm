module;

#include <fastgltf/types.hpp>

module model.gltf:hierarchy;

import common;
import model;
import std;

namespace model::gltf
{
	[[nodiscard]]
	ChildOnlyNode create_child_only_node(const fastgltf::Node& node) noexcept;

	[[nodiscard]]
	std::expected<Hierarchy, Error> create_hierarchy(const fastgltf::Asset& asset) noexcept;
}
