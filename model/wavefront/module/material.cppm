module;

#include <tiny_obj_loader.h>

module model.wavefront:material;

import common;
import model;
import std;
import std.compat;

namespace model::obj
{
	///
	/// @brief Texture loader function
	///
	/// @details Takes texture path as input, returns one of:
	/// - `std::monostate` if the texture doesn't exist or fails to load
	/// - `std::filesystem::path` if the texture is loaded from a file path
	/// - `std::vector<std::byte>` if the texture is loaded from memory
	///
	using TextureLoader =
		std::variant<std::monostate, std::filesystem::path, std::vector<std::byte>>(const std::string& path);

	struct TextureCache
	{
		std::vector<Texture> textures;
		std::map<std::string, size_t> path_texture_cache;  // maps a path to a texture ID in `textures`

		[[nodiscard]]
		std::optional<uint32_t> get_texture_id(
			const std::string& path,
			const std::function<TextureLoader>& texture_loader
		) noexcept;
	};

	// Get material parameters from tinyobj material
	[[nodiscard]]
	Material::Param get_material_param(const tinyobj::material_t& material) noexcept;

	// Convert all tinyobj materials into `MaterialList`
	[[nodiscard]]
	std::expected<MaterialList, Error> convert_materials(
		const std::function<TextureLoader>& texture_loader,
		std::span<const tinyobj::material_t> materials
	) noexcept;
}
