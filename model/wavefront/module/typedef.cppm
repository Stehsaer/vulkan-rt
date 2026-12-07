module;

#include <tiny_obj_loader.h>

module model.wavefront:type;

import std;
import std.compat;

namespace model::obj
{
	using TriangleIndices = std::array<tinyobj::index_t, 3>;
	using PrimitiveMaterialMap =
		std::vector<std::pair<std::optional<uint32_t>, std::vector<TriangleIndices>>>;
}
