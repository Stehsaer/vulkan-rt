module graphics.platform.common;

import util.set;

namespace graphics::platform
{
#define OPTIONAL(dst, flag, name)                                                                            \
	if ((flag) && available.contains(name)) (dst).emplace(name);

	static std::expected<std::set<std::string>, Error> check_layers(
		const InstanceFeature& feature,
		const std::set<std::string>& required_layers,
		const std::set<std::string>& optional_layers,
		const std::set<std::string>& available
	) noexcept
	{
		using util::set_operator::operator&;
		using util::set_operator::operator+;
		using util::set_operator::operator-;

		auto optional = optional_layers;
		OPTIONAL(optional, feature.validation, "VK_LAYER_KHRONOS_validation");

		const auto missing = required_layers - available;
		if (!missing.empty())
			return Error("Layer not supported", std::format("Some required layers not found: {}", missing));

		return (optional & available) + required_layers;
	}

	static std::expected<std::set<std::string>, Error> check_extensions(
		const InstanceFeature& feature,
		const std::set<std::string>& required_extensions,
		const std::set<std::string>& optional_extensions,
		const std::set<std::string>& available
	) noexcept
	{
		using util::set_operator::operator&;
		using util::set_operator::operator+;
		using util::set_operator::operator-;

		auto optional = optional_extensions;
		OPTIONAL(optional, feature.debug_util, "VK_EXT_debug_utils");

		const auto missing = required_extensions - available;
		if (!missing.empty())
			return Error(
				"Extension not supported",
				std::format("Some required extensions not found: {}", missing)
			);

		return (optional & available) + required_extensions;
	}

	static InstanceFeature detect_final_feature(
		const std::set<std::string>& layers,
		const std::set<std::string>& extensions
	) noexcept
	{
		return {
			.validation = layers.contains("VK_LAYER_KHRONOS_validation"),
			.debug_util = extensions.contains("VK_EXT_debug_utils"),
		};
	}

	std::expected<std::pair<vk::raii::Instance, InstanceFeature>, Error> create_instance(
		const vk::raii::Context& context,
		const InstanceProperty& property,
		const InstanceFeature& feature,
		const std::set<std::string>& required_layers,
		const std::set<std::string>& required_extensions,
		const std::set<std::string>& optional_layers,
		const std::set<std::string>& optional_extensions
	) noexcept
	{

		const auto available_layers_result = context.enumerateInstanceLayerProperties();
		if (!available_layers_result) return Error::from(available_layers_result);

		const auto available_layers = *available_layers_result
			| std::views::transform([](const vk::LayerProperties& layer_properties) {
				  return std::string(layer_properties.layerName.data());
			  })
			| std::ranges::to<std::set<std::string>>();

		const auto available_extensions_result = context.enumerateInstanceExtensionProperties();
		if (!available_extensions_result) return Error::from(available_extensions_result);

		const auto available_extensions = *available_extensions_result
			| std::views::transform([](const vk::ExtensionProperties& properties) {
				  return std::string(properties.extensionName.data());
			  })
			| std::ranges::to<std::set<std::string>>();

		auto layers = check_layers(feature, required_layers, optional_layers, available_layers);
		auto extensions =
			check_extensions(feature, required_extensions, optional_extensions, available_extensions);

		if (!layers) return layers.error();
		if (!extensions) return extensions.error();

		/* Create instance */

		const auto vk_appinfo = vk::ApplicationInfo{
			.pApplicationName = property.application_name.c_str(),
			.applicationVersion = property.application_version,
			.pEngineName = property.engine_name.c_str(),
			.engineVersion = property.engine_version,
			.apiVersion = config::API_VERSION,
		};

		const auto layers_vec = *layers | std::views::transform([](const std::string& layer) {
			return layer.c_str();
		}) | std::ranges::to<std::vector>();

		const auto extensions_vec = *extensions | std::views::transform([](const std::string& layer) {
			return layer.c_str();
		}) | std::ranges::to<std::vector>();

		const auto instance_create_info =
			vk::InstanceCreateInfo{.pApplicationInfo = &vk_appinfo}
				.setPEnabledLayerNames(layers_vec)
				.setPEnabledExtensionNames(extensions_vec);

		auto instance_result = context.createInstance(instance_create_info);
		if (!instance_result) return Error::from(instance_result);

		const auto final_feature = detect_final_feature(*layers, *extensions);

		return std::pair(std::move(*instance_result), final_feature);
	}
}
