module;

#include <imgui.h>

module main.ui.perf_window;

std::expected<void, Error> GpuPerfWindow::update(const graphics::RenderRuntime& runtime) noexcept
{
	auto stat_result = runtime.query_time(*pool);
	if (!stat_result) return stat_result.error().forward("Query performance failed");
	const auto stat = std::move(*stat_result);

	if (stat)
	{
		log_count++;
		for (const auto [sum, time] : std::views::zip(perf_sum, stat.value()))
			sum += time * device_period / 1.0e9;
	}

	const auto now = std::chrono::high_resolution_clock::now();
	if (log_count > 0
		&& std::chrono::duration_cast<std::chrono::duration<double>>(now - last_period).count()
			> display_interval)
	{
		for (const auto [disp, sum] : std::views::zip(perf_display, perf_sum))
		{
			disp = sum / log_count;
			sum = 0;
		}

		log_count = 0;
		last_period = now;
	}

	return {};
}

void GpuPerfWindow::display(const graphics::RenderSchedule& schedule) const noexcept
{
	if (ImGui::Begin("GPU Performance"))
	{
		if (ImGui::BeginTable("Perf", 2, ImGuiTableFlags_Borders))
		{
			ImGui::TableSetupColumn("Pass");
			ImGui::TableSetupColumn("Time/ms");
			ImGui::TableHeadersRow();

			for (const auto& [pass, perf] : std::views::zip(schedule.passes, perf_display))
			{
				ImGui::TableNextRow();

				ImGui::TableNextColumn();
				ImGui::Text("%s", pass.name.c_str());

				ImGui::TableNextColumn();
				ImGui::Text("%.3f", perf * 1.0e3);
			}

			ImGui::EndTable();
		}
	}
	ImGui::End();
}
