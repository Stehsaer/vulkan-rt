///
/// @brief Performance monitoring
///
export module main.ui.perf_window;

import common;
import graphics.render_sched;
import std;
import std.compat;

///
/// @brief Performance monitoring window
///
export class GpuPerfWindow
{
  public:

	///
	/// @brief Construct a new performance monitor window
	///
	/// @param device_period Timestamp period of device
	/// @param display_interval Display interval for UI, in seconds
	///
	explicit GpuPerfWindow(
		const graphics::RenderSchedule& schedule,
		double device_period,
		double display_interval = 0.5
	) :
		pool(std::make_unique<std::pmr::unsynchronized_pool_resource>()),
		display_interval(display_interval),
		device_period(device_period),
		last_period(std::chrono::high_resolution_clock::now()),
		perf_sum(schedule.passes.size(), pool.get()),
		perf_display(schedule.passes.size(), pool.get())
	{}

	///
	/// @brief Update performance data from runtime
	///
	[[nodiscard]]
	std::expected<void, Error> update(const graphics::RenderRuntime& runtime) noexcept;

	///
	/// @brief Display UI
	///
	void display(const graphics::RenderSchedule& schedule) const noexcept;

  private:

	std::unique_ptr<std::pmr::unsynchronized_pool_resource> pool;

	double display_interval;
	double device_period;
	std::chrono::high_resolution_clock::time_point last_period;

	size_t log_count = 0;
	std::pmr::vector<double> perf_sum;
	std::pmr::vector<double> perf_display;

  public:

	GpuPerfWindow(const GpuPerfWindow&) = delete;
	GpuPerfWindow(GpuPerfWindow&&) = default;
	GpuPerfWindow& operator=(const GpuPerfWindow&) = delete;

	GpuPerfWindow& operator=(GpuPerfWindow&& other) noexcept
	{
		// `perf_sum`/`perf_display` allocate from `pool`, so destroy before moving
		if (this != &other)
		{
			this->~GpuPerfWindow();
			std::construct_at(this, std::move(other));
		}
		return *this;
	}
};
