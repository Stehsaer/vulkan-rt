///
/// @brief Provides common constants and util functions for a full-screen graphics pipeline
///
export module render.util.fullscreen;

import common;
import render.util.constant;
import std.compat;
import vulkan;

export namespace render::fullscreen
{
	///
	/// @brief Vertex input state for fullscreen pipelines (no vertex attributes)
	///
	constexpr auto VERTEX_INPUT_STATE = vk::PipelineVertexInputStateCreateInfo{};

	///
	/// @brief Dynamic state info for fullscreen pipelines
	///
	constexpr auto DYNAMIC_STATE_INFO = vk::PipelineDynamicStateCreateInfo{
		.dynamicStateCount = static_cast<uint32_t>(constant::DYNAMIC_VIEWPORT_DYNSTATE.size()),
		.pDynamicStates = constant::DYNAMIC_VIEWPORT_DYNSTATE.data(),
	};

	///
	/// @brief Get the fullscreen triangle vertex shader module
	/// @returns Shader module
	///
	[[nodiscard]]
	std::expected<vk::raii::ShaderModule, Error> get_vertex_shader(const vk::raii::Device& device) noexcept;
}
