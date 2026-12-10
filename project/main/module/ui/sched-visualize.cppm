module;

#include <imgui.h>

export module main.ui.sched_visualize;

import common;
import graphics.render_sched;
import std;
import std.compat;

///
/// @brief Visualizer for the render schedule
///
///
export class ScheduleVisualizer
{
  public:

	///
	/// @brief Create a new visualizer, containing precomputed data
	///
	explicit ScheduleVisualizer(const graphics::RenderSchedule& schedule) noexcept;

	///
	/// @brief Run the visualizer
	///
	void visualize(const graphics::RenderSchedule& schedule) const noexcept;

  private:

	static constexpr auto GREEN_COLOR = IM_COL32(76, 175, 80, 255);    // Green 500
	static constexpr auto RED_COLOR = IM_COL32(255, 87, 34, 255);      // Deep Orange 500
	static constexpr auto YELLOW_COLOR = IM_COL32(255, 235, 59, 255);  // Yellow 500
	static constexpr auto BLUE_COLOR = IM_COL32(33, 150, 243, 255);    // Blue 500

	static constexpr auto BG_ALPHA = 0.3f;

	struct LevelInfo
	{
		std::string display_name;
		bool is_external;
	};

	size_t vram_per_frame;
	std::flat_map<std::tuple<graphics::RenderImageHandle, uint32_t, bool>, LevelInfo> image_levels;

	void overview_tab(const graphics::RenderSchedule& schedule) const noexcept;
	void pass_table_tab(const graphics::RenderSchedule& schedule) const noexcept;

  public:

	ScheduleVisualizer(const ScheduleVisualizer&) = default;
	ScheduleVisualizer(ScheduleVisualizer&&) = default;
	ScheduleVisualizer& operator=(const ScheduleVisualizer&) = default;
	ScheduleVisualizer& operator=(ScheduleVisualizer&&) = default;
};
