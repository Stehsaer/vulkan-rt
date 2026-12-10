module;

#include <imgui.h>

#include "common/lambda.hpp"

module main.ui.sched_visualize;

import common;
import glm;
import vulkan;

namespace
{
	size_t image_vram(const graphics::RenderImageSlotMetadata::Internal& info) noexcept
	{
		const auto component_count = vk::componentCount(info.format);

		size_t bits_per_texel = 0;
		for (const auto comp : std::views::iota(0_u8, component_count))
			bits_per_texel += vk::componentBits(info.format, comp);

		size_t total_bits = 0;
		for (const auto level : std::views::iota(0_u32, info.levels))
		{
			const auto width = std::max(1_u32, info.extent.x >> level);
			const auto height = std::max(1_u32, info.extent.y >> level);

			total_bits += width * height * bits_per_texel;
		}

		return total_bits / 8;
	}

}

ScheduleVisualizer::ScheduleVisualizer(const graphics::RenderSchedule& schedule) noexcept
{
	vram_per_frame = std::ranges::fold_left(
		schedule.image_slots
			| std::views::filter([](const auto& x) { return !x.is_external(); })
			| std::views::transform(MEM_FN_LAMBDA(internal))
			| std::views::transform([](const auto& info) { return image_vram(info); }),
		0zu,
		std::plus()
	);

	for (const auto& [image_idx, image] : std::views::enumerate(schedule.images))
	{
		const auto& image_slot = schedule.image_slots.at(image.slot);

		if (image_slot.is_external())
		{
			image_levels.emplace(
				std::tuple(image_idx, 0, false),
				LevelInfo{
					.display_name = image.name,
					.is_external = true,
				}
			);
			continue;
		}

		const auto& internal_image_slot = image_slot.internal();
		if (internal_image_slot.levels == 1)
		{
			image_levels.emplace(
				std::tuple(image_idx, 0, false),
				LevelInfo{
					.display_name = image.name,
					.is_external = false,
				}
			);

			if (internal_image_slot.require_clear)
				image_levels.emplace(
					std::tuple(image_idx, 0, true),
					LevelInfo{
						.display_name = std::format("*{}", image.name),
						.is_external = false,
					}
				);
		}
		else
		{
			for (const auto level : std::views::iota(0_u32, internal_image_slot.levels))
			{
				image_levels.emplace(
					std::tuple(image_idx, level, false),
					LevelInfo{
						.display_name = std::format("{}[{}]", image.name, level),
						.is_external = false,
					}
				);
			}

			if (internal_image_slot.require_clear)
				for (const auto level : std::views::iota(0_u32, internal_image_slot.levels))
				{
					image_levels.emplace(
						std::tuple(image_idx, level, false),
						LevelInfo{
							.display_name = std::format("*{}[{}]", image.name, level),
							.is_external = false,
						}
					);
				}
		}
	}
}

void ScheduleVisualizer::overview_tab(const graphics::RenderSchedule& schedule) const noexcept
{
	ImGui::BulletText(
		"%zu images (%zu slots, %zu reused)",
		schedule.images.size(),
		schedule.image_slots.size(),
		schedule.images.size() - schedule.image_slots.size()
	);

	ImGui::BulletText(
		"%zu image views (%zu slots, %zu reused)",
		schedule.views.size(),
		schedule.view_slots.size(),
		schedule.views.size() - schedule.view_slots.size()
	);

	ImGui::BulletText("%zu passes", schedule.passes.size());

	ImGui::BulletText("VRAM/frame: %.2f MiB", static_cast<double>(vram_per_frame) / 1048576);
}

void ScheduleVisualizer::pass_table_tab(const graphics::RenderSchedule& schedule) const noexcept
{
	ImGui::PushStyleVar(ImGuiStyleVar_TableAngledHeadersAngle, glm::radians(-35.0));
	if (ImGui::BeginTable(
			"pass",
			image_levels.size() + 1,
			ImGuiTableFlags_ScrollX | ImGuiTableFlags_ScrollY | ImGuiTableFlags_Borders
		))
	{
		ImGui::TableSetupColumn("Pass", ImGuiTableColumnFlags_WidthFixed);
		ImGui::TableSetupScrollFreeze(1, 0);
		for (const auto& level : std::views::values(image_levels))
		{
			ImGui::TableSetupColumn(
				level.display_name.c_str(),
				ImGuiTableColumnFlags_AngledHeader | ImGuiTableColumnFlags_WidthFixed,
				25.0
			);
		}

		ImGui::TableAngledHeadersRow();

		for (const auto& pass : schedule.passes)
		{
			ImGui::TableNextRow();

			ImGui::TableSetColumnIndex(0);
			ImGui::Text("%s", pass.name.c_str());

			for (const auto& [image, level, usage] : pass.image_usages)
			{
				const auto level_iter = image_levels.find({image.id(), level, usage.prev_frame});
				const auto level_idx = std::distance(image_levels.begin(), level_iter);

				ImGui::TableSetColumnIndex(level_idx + 1);

				const auto [read, write] = usage.rw();

				ImU32 color;
				const char* text;
				if (read && write)
				{
					color = YELLOW_COLOR;
					text = "RW";
				}
				else if (read)
				{
					color = GREEN_COLOR;
					text = "R";
				}
				else if (write)
				{
					color = RED_COLOR;
					text = "W";
				}
				else
				{
					color = IM_COL32(0, 0, 0, 0);
					text = "";
				}

				color = ImGui::GetColorU32(color, BG_ALPHA);

				ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg, color);
				ImGui::Text("%s", text);
			}
		}

		ImGui::EndTable();
	}
	ImGui::PopStyleVar();
}

void ScheduleVisualizer::visualize(const graphics::RenderSchedule& schedule) const noexcept
{
	if (ImGui::Begin("Schedule Visualizer") && ImGui::BeginTabBar("Primary"))
	{
		if (ImGui::BeginTabItem("Overview"))
		{
			overview_tab(schedule);
			ImGui::EndTabItem();
		}
		if (ImGui::BeginTabItem("Pass Table"))
		{
			pass_table_tab(schedule);
			ImGui::EndTabItem();
		}
		ImGui::EndTabBar();
	}
	ImGui::End();
}
