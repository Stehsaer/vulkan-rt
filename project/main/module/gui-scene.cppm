module;

#include <SDL3/SDL_events.h>

///
/// @brief A GUI-only scene utility
///
export module main.gui_scene;

import common;
import glm;
import graphics;
import graphics.idle_barrier;
import graphics.platform.windowed;
import graphics.render_sched;
import render.pass.final;
import std;
import vulkan;

///
/// @brief Abstraction of a simple GUI-only scene.
/// @details Inherit and implement the interfaces, then the class becomes a valid `graphics::Scene`
///
export class GuiOnlyScene : public graphics::Scene
{
  public:

	virtual ~GuiOnlyScene() = default;

	explicit GuiOnlyScene(const graphics::WindowedDevice& device) :
		idle_barrier(device.get().device)
	{}

  private:

	struct RenderRuntime
	{
		graphics::RenderRuntime resource;
		graphics::RenderAttachmentHandle swapchain;
		render::FinalPass pass;
	};

	std::optional<RenderRuntime> runtime = std::nullopt;
	graphics::IdleBarrier idle_barrier;
	bool quit_signaled = false;

	/* Interfaces */

	///
	/// @brief An interface for the GUI-only scene to get the ImGui context
	///
	[[nodiscard]]
	virtual graphics::ImGuiContext& get_imgui_context() noexcept = 0;

	///
	/// @brief Interfaces that runs the actual GUI logic
	///
	/// @param quit_signaled `true` if quit is signaled from the environment
	///
	[[nodiscard]]
	virtual std::expected<void, Error> on_gui(bool quit_signaled) noexcept = 0;

	/* Implementations */

	[[nodiscard]]
	bool should_force_refresh() noexcept final;

	[[nodiscard]]
	std::expected<void, Error> on_refresh(
		const graphics::Context& context,
		vk::Format swapchain_format,
		glm::u32vec2 swapchain_extent
	) noexcept final;

	void on_event(const SDL_Event& event) noexcept final;

	[[nodiscard]]
	std::expected<void, Error> on_logic(const graphics::Context& context, glm::u32vec2 extent) noexcept final;

	[[nodiscard]]
	std::expected<void, Error> on_prepare(
		const graphics::Context& context,
		glm::u32vec2 extent
	) noexcept final;

	[[nodiscard]]
	std::expected<void, Error> on_render(
		const vk::raii::CommandBuffer& command_buffer,
		glm::u32vec2 extent,
		graphics::AttachmentView swapchain
	) noexcept final;

  public:

	GuiOnlyScene(const GuiOnlyScene&) = delete;
	GuiOnlyScene(GuiOnlyScene&&) = default;
	GuiOnlyScene& operator=(const GuiOnlyScene&) = delete;
	GuiOnlyScene& operator=(GuiOnlyScene&&) = default;
};
