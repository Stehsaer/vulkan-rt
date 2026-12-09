export module graphics.platform.common:instance;

import common;
import graphics;
import std;
import vulkan;

export namespace graphics::platform
{
	///
	/// @brief Create a vulkan instance
	///
	/// @param required_layers Required layers, in addition to implied layers
	/// @param required_extensions Required extensions, in addition to implied extensions
	/// @param optional_layers Optional layers, in addition to implied layers
	/// @param optional_extensions Optional extensions, in addition to implied extensions
	/// @return Created instance, and its final feature
	///
	[[nodiscard]]
	std::expected<std::pair<vk::raii::Instance, InstanceFeature>, Error> create_instance(
		const vk::raii::Context& context,
		const InstanceProperty& property,
		const InstanceFeature& feature,
		const std::set<std::string>& required_layers = {},
		const std::set<std::string>& required_extensions = {},
		const std::set<std::string>& optional_layers = {},
		const std::set<std::string>& optional_extensions = {}
	) noexcept;
}
