module;

module model.wavefront:hierarchy;

import model;
import std.compat;

namespace model::obj
{
	// Create a flat hierarchy
	[[nodiscard]]
	Hierarchy create_hierarchy(uint32_t mesh_count) noexcept;
}
