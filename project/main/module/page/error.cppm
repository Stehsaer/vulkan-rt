///
/// @brief Error displaying page
///
export module main.page.error;

import common;
import common.page;
import graphics.platform.windowed;
import main.graphics_context;
import main.gui_scene;
import std;

namespace page
{
	///
	/// @brief Error displaying page
	///
	export class ErrorPage : public GuiOnlyScene, public Page
	{
	  public:

		explicit ErrorPage(
			const std::shared_ptr<GraphicsContext>& context,
			Error error,
			std::string error_title,
			std::string hint_message
		) :
			GuiOnlyScene(context->device),
			context(context),
			error(std::move(error)),
			error_title(std::move(error_title)),
			hint_message(std::move(hint_message))
		{}

		[[nodiscard]]
		std::expected<std::unique_ptr<Page>, Error> run() noexcept override;

	  private:

		std::shared_ptr<GraphicsContext> context;
		Error error;
		std::string error_title;
		std::string hint_message;

		bool quit_signaled = false;
		std::unique_ptr<std::pmr::unsynchronized_pool_resource> pool =
			std::make_unique<std::pmr::unsynchronized_pool_resource>();

		// `true` if the page should quit after this frame, `false` otherwise
		[[nodiscard]]
		std::expected<void, Error> on_gui(bool quit_signaled) noexcept override;

		[[nodiscard]]
		graphics::ImGuiContext& get_imgui_context() noexcept override
		{
			return context->imgui;
		}

	  public:

		ErrorPage(const ErrorPage&) = delete;
		ErrorPage(ErrorPage&&) = default;
		ErrorPage& operator=(const ErrorPage&) = delete;
		ErrorPage& operator=(ErrorPage&&) = default;
	};
}
