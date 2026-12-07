#pragma once

#include "vulkan/platform/headless/device.hpp"

namespace graphics
{
	///
	/// @brief Get the headless test context
	///
	/// @return Reference to the headless test context
	///
	[[nodiscard]]
	const graphics::HeadlessDevice& get_test_context() noexcept;
}
