///
/// @brief Graphics context for the program
///
export module main.graphics_context;

import common;
import graphics;
import graphics.idle_barrier;
import graphics.platform.windowed;
import std;

///
/// @brief Graphics context struct for the entire program
///
export struct GraphicsContext
{
	graphics::WindowedInstance instance;
	graphics::WindowedDevice device;
	graphics::SwapchainContext swapchain;
	graphics::ImGuiContext imgui;
	graphics::SceneRenderResource scene_render_resource;
	graphics::IdleBarrier idle_barrier;

	[[nodiscard]]
	static std::expected<GraphicsContext, Error> create() noexcept;
};
