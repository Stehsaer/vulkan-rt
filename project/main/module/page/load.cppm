///
/// @brief Page showing ongoing loading progress
///
export module main.page.load;

import common;
import common.page;
import container.async;
import container.tagged_type;
import graphics;
import graphics.idle_barrier;
import graphics.platform.windowed;
import main.argument;
import main.graphics_context;
import main.gui_scene;
import model.gltf;
import render.model;
import std;

namespace page
{
	///
	/// @brief Page showing ongoing loading progress
	///
	export class LoadPage : public GuiOnlyScene, public Page
	{
	  public:

		///
		/// @brief Create a loading page
		///
		/// @param context Graphics context
		/// @param argument Argument input
		/// @return Created load page or error
		///
		[[nodiscard]]
		static std::expected<LoadPage, Error> from(
			const std::shared_ptr<GraphicsContext>& context,
			Argument argument
		) noexcept;

		[[nodiscard]]
		std::expected<std::unique_ptr<Page>, Error> run() noexcept override;

	  private:

		[[nodiscard]]
		std::expected<void, Error> on_gui(bool quit_signaled) noexcept override;

		[[nodiscard]]
		graphics::ImGuiContext& get_imgui_context() noexcept override
		{
			return context->imgui;
		}

		enum class TaskProgressState
		{
			Preparing,
			Parsing,
			Processing,
		};

		using TaskProgress = util::SyncedEnumVariant<
			util::Tag<TaskProgressState::Preparing>,
			util::Tag<TaskProgressState::Parsing, std::shared_ptr<const model::gltf::Progress>>,
			util::Tag<TaskProgressState::Processing, std::shared_ptr<const render::Model::Progress>>
		>;

		struct Task
		{
			std::unique_ptr<render::MaterialLayout> material_layout;
			std::unique_ptr<TaskProgress> progress;
			util::Future<std::expected<std::tuple<render::Model, render::Tlas>, Error>> model_future;
		};

		std::shared_ptr<GraphicsContext> context;
		graphics::IdleBarrier idle_barrier;
		Task task;

		static std::expected<std::tuple<render::Model, render::Tlas>, Error> load_model_task(
			std::shared_ptr<GraphicsContext> context,
			const render::MaterialLayout& material_layout,
			Argument argument,
			TaskProgress& progress
		) noexcept;

		/*===== Construct =====*/

		explicit LoadPage(const std::shared_ptr<GraphicsContext>& context, Task task) :
			GuiOnlyScene(context->device),
			context(context),
			idle_barrier(this->context->idle_barrier),
			task(std::move(task))
		{}

	  public:

		LoadPage(const LoadPage&) = delete;
		LoadPage(LoadPage&&) = default;
		LoadPage& operator=(const LoadPage&) = delete;

		LoadPage& operator=(LoadPage&& other) noexcept
		{
			// `task.model_future` references `task.material_layout`/`task.progress`; destroy first
			if (this != &other)
			{
				this->~LoadPage();
				std::construct_at(this, std::move(other));
			}
			return *this;
		}
	};
}
