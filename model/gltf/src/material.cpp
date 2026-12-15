module;

#include <fastgltf/types.hpp>

module model.gltf;

import :fastgltf_vec;
import :material;

namespace model::gltf
{
	static glm::mat3 transform_to_mat(const fastgltf::TextureTransform& transform) noexcept
	{
		const auto c = glm::cos(transform.rotation);
		const auto s = glm::sin(transform.rotation);
		return {
			glm::vec3(c, -s, 0.0f) * transform.uvScale.x(),
			glm::vec3(s, c, 0.0f) * transform.uvScale.y(),
			glm::vec3(transform.uvOffset.x(), transform.uvOffset.y(), 1.0f)
		};
	}

	Material parse_material(const fastgltf::Material& material) noexcept
	{
		Material::Param param;
		param.base_color_factor = to_glm(material.pbrData.baseColorFactor);
		param.emissive_factor = to_glm(material.emissiveFactor) * material.emissiveStrength;
		param.alpha_cutoff = material.alphaCutoff;
		param.metallic_factor = material.pbrData.metallicFactor;
		param.roughness_factor = material.pbrData.roughnessFactor;
		param.normal_scale = glm::vec2(
			material.normalTexture.transform([](const auto& info) { return info.scale; }).value_or(1.0f)
		);

		if (material.pbrData.baseColorTexture.has_value()
			&& material.pbrData.baseColorTexture->transform != nullptr)
			param.albedo_uvmat = transform_to_mat(*material.pbrData.baseColorTexture->transform);

		if (material.normalTexture.has_value() && material.normalTexture->transform != nullptr)
			param.normal_uvmat = transform_to_mat(*material.normalTexture->transform);

		if (material.pbrData.metallicRoughnessTexture.has_value()
			&& material.pbrData.metallicRoughnessTexture->transform != nullptr)
			param.orm_uvmat = transform_to_mat(*material.pbrData.metallicRoughnessTexture->transform);

		if (material.emissiveTexture.has_value() && material.emissiveTexture->transform != nullptr)
			param.emissive_uvmat = transform_to_mat(*material.emissiveTexture->transform);

		Material::Mode mode;
		mode.double_sided = material.doubleSided;
		switch (material.alphaMode)
		{
		case fastgltf::AlphaMode::Opaque:
			mode.alpha_mode = AlphaMode::Opaque;
			break;
		case fastgltf::AlphaMode::Mask:
			mode.alpha_mode = AlphaMode::Mask;
			break;
		case fastgltf::AlphaMode::Blend:
			mode.alpha_mode = AlphaMode::Blend;
			break;
		}

		const auto get_texture_index = [](const auto& info) {
			return info.textureIndex;
		};

		TextureSet texture_set;
		texture_set.albedo = material.pbrData.baseColorTexture.transform(get_texture_index);
		texture_set.emissive = material.emissiveTexture.transform(get_texture_index);
		texture_set.normal = material.normalTexture.transform(get_texture_index);
		texture_set.roughness_metallic =
			material.pbrData.metallicRoughnessTexture.transform(get_texture_index);

		return {
			.param = param,
			.mode = mode,
			.texture_set = texture_set,
		};
	}

	std::expected<MaterialList, Error> parse_materials(Asset& asset, std::vector<Texture> textures) noexcept
	{
		auto materials =
			asset.materials | std::views::transform(parse_material) | std::ranges::to<std::vector>();

		auto result = MaterialList::create(std::move(textures), std::move(materials));
		if (!result) return result.error().forward("Create material list failed");
		return result;
	}
}
