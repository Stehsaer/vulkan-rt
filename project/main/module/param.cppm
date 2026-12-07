///
/// @brief Render parameters
///
export module main.param;

import common;
import common.camera;
import glm;
import render.pass.auto_exposure;
import render.pass.direct_light;
import render.pass.interface;
import std;

export {
	///
	/// @brief Exposure parameters
	///
	///
	struct Exposure
	{
		float adaptation_rate = 1.0f;  // Higher value for faster adaptation
		float exposure_ev = 0.0f;      // EV value (log2 value of exposure mult)

		///
		/// @brief Configuration UI
		///
		void config_ui() noexcept;

		///
		/// @brief Get exposure parameters
		///
		/// @param dt Delta-time since last frame
		/// @param extent Swapchain extent
		/// @return Exposure parameters
		///
		[[nodiscard]]
		render::ExposureParam get(float dt, glm::u32vec2 extent) const noexcept;
	};

	///
	/// @brief Camera parameters
	///
	struct Camera
	{
		/*===== Parameters =====*/

		camera::CenterView target_view = {
			.center_position = {0.0, 0.0, 0.0},
			.distance = 3.0,
			.pitch_degrees = 30.0,
			.yaw_degrees = 45.0,
		};

		camera::PerspectiveProjection projection = {
			.fov_degrees = 50.0,
			.near = 0.01,
			.far = std::nullopt,  // Defaults to infinite-z
		};

		/*===== States =====*/

		std::optional<glm::dmat4> prev_view_proj_matrix = std::nullopt;
		std::optional<glm::dvec3> prev_camera_pos = std::nullopt;

		std::optional<camera::CenterView> curr_view = std::nullopt;
		double smooth_factor = 10;

		/*===== Functions =====*/

		///
		/// @brief Update the parameters based in mouse/keyboard input
		///
		/// @param extent Swapchain extent
		///
		void update_view(glm::u32vec2 extent) noexcept;

		///
		/// @brief Configuration UI
		///
		void config_ui() noexcept;

		///
		/// @brief Get camera parameters and update internal state
		///
		/// @param extent Swapchain extent
		/// @return Camera parameters
		///
		[[nodiscard]]
		render::Camera get_and_update(glm::u32vec2 extent) noexcept;
	};

	///
	/// @brief Primary light parameters
	///
	///
	struct PrimaryLight
	{
		float light_yaw_deg = 0.0f, light_pitch_deg = 45.0f;
		glm::vec3 light_color = glm::vec3(1.00f, 0.94f, 0.90f);
		float light_intensity = glm::pi<float>();
		float light_size_deg = 1;

		///
		/// @brief Configuration UI
		///
		void config_ui() noexcept;

		///
		/// @brief Get direct light parameters
		///
		/// @return Direct light parameters
		///
		[[nodiscard]]
		render::DirectLight get() const noexcept;
	};

	///
	/// @brief Parameters
	///
	struct Param
	{
		Camera camera;
		PrimaryLight primary_light;
		Exposure exposure;

		///
		/// @brief UI configuration window
		///
		/// @param extent Swapchain extent
		///
		void ui(glm::u32vec2 extent) noexcept;
	};
}
