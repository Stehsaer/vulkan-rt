export module graphics:config;

import std.compat;
import vulkan;

export namespace graphics::config
{
	///
	/// @brief Current build profile (debug/release)
	///
#ifdef NDEBUG
	constexpr bool DEBUG = false;
#else
	constexpr bool DEBUG = true;
#endif

	///
	/// @brief Default setup for validation layer. Enabled in debug profile.
	///
	constexpr bool DEFAULT_VALIDATION_ENABLED = DEBUG;

	///
	/// @brief Default setup for robust buffer access. Enabled in debug profile
	///
	constexpr bool DEFAULT_ROBUST_BUFFER_ACCESS_ENABLED = DEBUG;

	///
	/// @brief Default API version. Currently vk 1.4
	///
	constexpr uint32_t API_VERSION = vk::ApiVersion14;
}
