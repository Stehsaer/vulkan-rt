module;

#include <coro/sync_wait.hpp>
#include <coro/thread_pool.hpp>
#include <imgui.h>
#include <libassert/assert.hpp>

module main.page.load;

import glm;
import main.page.error;
import main.page.render;
import util.overload;

namespace page
{
	std::expected<std::tuple<render::Model, render::Tlas>, Error> LoadPage::load_model_task(
		std::shared_ptr<GraphicsContext> context,  // NOLINT: intended to own
		const render::MaterialLayout& material_layout,
		Argument argument,
		TaskProgress& progress
	) noexcept
	{
		const auto start_time = std::chrono::high_resolution_clock::now();

		const auto arg = std::move(argument);
		auto thread_pool = coro::thread_pool::make_unique();

		/* Load gltf model */

		auto [gltf_parsing_task, gltf_parsing_progress] =
			model::gltf::load_from_file(*thread_pool, std::filesystem::path(arg.model_path));
		progress.set<TaskProgressState::Parsing>(gltf_parsing_progress);
		auto gltf_parsing_result = coro::sync_wait(std::move(gltf_parsing_task));

		if (!gltf_parsing_result) return gltf_parsing_result.error().forward("Parse gltf model failed");
		auto gltf_model = std::move(*gltf_parsing_result);

		/* Load render model */

		const auto texture_load_opt = render::TextureList::LoadOption{
			.color_load_strategy = render::Texture::ColorLoadStrategy::BalancedBC,
			.exit_on_failed_load = true,
		};

		auto [model_task, model_progress] = render::Model::create(
			*thread_pool,
			context->device.get(),
			material_layout,
			gltf_model,
			{.texture_load_option = texture_load_opt}
		);
		progress.set<TaskProgressState::Processing>(model_progress);

		auto model_loading_result = coro::sync_wait(std::move(model_task));
		if (!model_loading_result) return model_loading_result.error().forward("Load model failed");
		auto model = std::move(*model_loading_result);

		const auto transforms = model.hierarchy.compute_transforms(glm::mat4(1.0));
		auto tlas_result = render::Tlas::build(context->device.get(), model, transforms);
		if (!tlas_result) return tlas_result.error().forward("Create TLAS for scene failed");
		auto tlas = std::move(*tlas_result);

		const auto end_time = std::chrono::high_resolution_clock::now();
		const std::chrono::duration<double> elapsed = end_time - start_time;
		std::println("Model loaded in {:.3f} seconds", elapsed.count());

		return std::make_tuple(std::move(model), std::move(tlas));
	}

	std::expected<LoadPage, Error> LoadPage::from(
		const std::shared_ptr<GraphicsContext>& context,
		Argument argument
	) noexcept
	{
		auto material_layout_result = render::MaterialLayout::create(context->device.get());
		if (!material_layout_result)
			return material_layout_result.error().forward("Create material layout failed");

		auto material_layout = std::make_unique<render::MaterialLayout>(std::move(*material_layout_result));
		auto progress = std::make_unique<TaskProgress>(TaskProgress::from<TaskProgressState::Preparing>());
		auto model_future = std::async(
			std::launch::async,
			load_model_task,
			context,
			std::cref(*material_layout),
			std::move(argument),
			std::ref(*progress)
		);

		return LoadPage(
			context,
			Task{
				.material_layout = std::move(material_layout),
				.progress = std::move(progress),
				.model_future = util::Future(std::move(model_future)),
			}
		);
	}

	std::expected<std::unique_ptr<Page>, Error> LoadPage::run() noexcept
	{
		while (true)
		{
			if (const auto result = render(
					context->instance,
					context->device,
					context->swapchain,
					context->scene_render_resource
				);
				!result)
				return result.error().forward("Render page failed");

			if (task.model_future.ready())
			{
				auto result = std::move(task.model_future).get();
				if (!result)
					return std::make_unique<ErrorPage>(
						context,
						result.error(),
						"Load Procedure Failed",
						std::format(
							"{}. Check the path or the model and try again",
							result.error().root()->message
						)
					);

				auto [model, tlas] = std::move(*result);

				auto render_page = RenderPage::create(context, std::move(model), std::move(tlas));
				if (!render_page) return render_page.error().forward("Create render page failed");

				return std::move(*render_page).as_ptr();
			}
		}
	}

	static void begin_centered_window(const std::string& title)
	{
		const auto* viewport = ImGui::GetMainViewport();
		ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
		ImGui::SetNextWindowCollapsed(false, ImGuiCond_Always);
		ImGui::SetNextWindowSizeConstraints({0, 0}, {viewport->Size.x / 2, viewport->Size.y / 2});

		ImGui::Begin(
			title.c_str(),
			nullptr,
			ImGuiWindowFlags_AlwaysAutoResize
				| ImGuiWindowFlags_NoTitleBar
				| ImGuiWindowFlags_NoMove
				| ImGuiWindowFlags_NoResize
				| ImGuiWindowFlags_NoSavedSettings
		);
	}

	template <auto S>
	static void progress_bar_impl(const util::Tag<S>&) noexcept
	{
		ImGui::ProgressBar(-1.0f * ImGui::GetTime());
	}

	template <auto S>
	static void progress_bar_impl(const util::Tag<S, util::ProgressRef>& state) noexcept
	{
		ImGui::ProgressBar(state.value.get_progress().value_or(0.0));
	}

	static constexpr auto progress_bar_lambda = [](auto&& state) {
		progress_bar_impl(state);
	};

	static const char* get_gltf_progress_text(model::gltf::ProgressState state) noexcept
	{
		switch (state)
		{
		case model::gltf::ProgressState::Parsing:
			return "Parsing gltf model...";
		case model::gltf::ProgressState::Material:
			return "Locating materials...";
		case model::gltf::ProgressState::Mesh:
			return "Building meshes...";
		case model::gltf::ProgressState::Hierarchy:
			return "Building hierarchy...";
		default:
			UNREACHABLE("Invalid state");
		}
	}

	static const char* get_render_progress_text(render::Model::ProgressState state) noexcept
	{
		switch (state)
		{
		case render::Model::ProgressState::Preparing:
			return "";
		case render::Model::ProgressState::Mesh:
			return "Processing meshes...";
		case render::Model::ProgressState::Material:
			return "Processing materials...";
		case render::Model::ProgressState::Blas:
			return "Creating BLAS...";
		default:
			UNREACHABLE("Invalid state", state);
		}
	}

	std::expected<void, Error> LoadPage::on_gui(bool quit_signaled [[maybe_unused]]) noexcept
	{
		begin_centered_window("Loading");
		switch (task.progress->tag())
		{
		case TaskProgressState::Preparing:
			ImGui::Text("Preparing...");
			ImGui::ProgressBar(-1.0f * ImGui::GetTime());
			break;

		case TaskProgressState::Parsing:
		{
			const auto& state = *task.progress->get<TaskProgressState::Parsing>();
			ImGui::Text(
				"(%zu/%zu) %s",
				state.index() + 1,
				state.tag_count(),
				get_gltf_progress_text(state.tag())
			);
			state.visit(progress_bar_lambda);
			break;
		}
		case TaskProgressState::Processing:
		{
			const auto& state = *task.progress->get<TaskProgressState::Processing>();
			ImGui::Text(
				"(%zu/%zu) %s",
				state.index() + 1,
				state.tag_count(),
				get_render_progress_text(state.tag())
			);
			state.visit(
				util::Overload(
					[]<auto S>(const util::Tag<S>& state) { progress_bar_lambda(state); },
					[]<auto S, typename T>(const util::Tag<S, std::shared_ptr<T>>& state) {
						state.value->visit(progress_bar_lambda);
					}
				)
			);
			break;
		}
		}
		ImGui::End();

		return {};
	}
}
