module;

#include <imgui.h>

module main.page.error;

namespace page
{
	std::expected<std::unique_ptr<Page>, Error> ErrorPage::run() noexcept
	{
		while (!quit_signaled)
		{
			if (const auto result = render(
					context->instance,
					context->device,
					context->swapchain,
					context->scene_render_resource
				);
				!result)
				return result.error().forward("Render page failed");
		}

		return nullptr;
	}

	std::expected<void, Error> ErrorPage::on_gui(bool quit_signaled) noexcept
	{
		const auto viewport_size = ImGui::GetIO().DisplaySize;
		ImGui::SetNextWindowPos({viewport_size.x / 2, viewport_size.y / 2}, ImGuiCond_Always, {0.5f, 0.5f});
		ImGui::SetNextWindowCollapsed(false, ImGuiCond_Always);
		ImGui::SetNextWindowSizeConstraints(
			{viewport_size.x / 3, 0},
			{viewport_size.x / 4 * 3, viewport_size.y / 4 * 3}
		);

		ImGui::PushStyleVarX(ImGuiStyleVar_WindowTitleAlign, 0.5);
		ImGui::Begin(
			error_title.c_str(),
			nullptr,
			ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove
		);

		ImGui::TextWrapped("%s", hint_message.c_str());
		ImGui::Separator();
		if (ImGui::TreeNode("Details"))
		{
			for (const auto& [idx, error] : std::views::enumerate(error.chain()))
			{
				std::pmr::string error_message(pool.get());
				std::format_to(std::back_inserter(error_message), "[#{}] {:msg}\n", idx, error);
				ImGui::BulletText("%s", error_message.c_str());
			}
			ImGui::TreePop();
		}

		ImGui::End();
		ImGui::PopStyleVar();

		this->quit_signaled |= quit_signaled;
		return {};
	}
}
