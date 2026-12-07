module;

#include <imgui.h>
#include <libassert/assert.hpp>

module main.param;

void Exposure::config_ui() noexcept
{
	ImGui::SliderFloat(
		"Adaptation Rate",
		&adaptation_rate,
		0.1f,
		10.0f,
		"%.1f",
		ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp
	);

	ImGui::SliderFloat("Exposure", &exposure_ev, -5.0f, 5.0f, "%.1f EV", ImGuiSliderFlags_AlwaysClamp);
}

render::ExposureParam Exposure::get(float dt, glm::u32vec2 extent) const noexcept
{
	return {
		.min_log_luminance = glm::log(1.0e-5f),
		.max_log_luminance = glm::log(1.0e3f),
		.delta_time = dt,
		.exposure_mult = glm::pow(2.0f, exposure_ev),
		.adaptation_rate = adaptation_rate,
		.image_size = extent,
	};
}

void Camera::update_view(glm::u32vec2 extent) noexcept
{
	auto& io = ImGui::GetIO();

	if (!io.WantCaptureMouse)
	{
		const auto mouse_delta = glm::vec2(io.MouseDelta.x, io.MouseDelta.y) / glm::vec2(extent);
		const auto mouse_scroll = io.MouseWheel;

		if (ImGui::IsMouseDown(ImGuiMouseButton_Right)) target_view = target_view.mouse_rotate(mouse_delta);

		if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
			target_view = target_view.mouse_pan(mouse_delta, extent.x / static_cast<double>(extent.y), 1.0);

		target_view = target_view.mouse_scroll(mouse_scroll);
	}

	curr_view = camera::CenterView::mix(
		curr_view.value_or(target_view),
		target_view,
		glm::clamp(smooth_factor * io.DeltaTime, 0.0, 1.0)
	);
}

void Camera::config_ui() noexcept
{
	float temp_near = projection.near, temp_fov = projection.fov_degrees;

	ImGui::SliderFloat("FOV", &temp_fov, 30.0f, 150.0f, "%.0f deg");
	ImGui::SliderFloat("Near Plane", &temp_near, 0.001f, 1.0f, "%.3f", ImGuiSliderFlags_Logarithmic);

	projection.fov_degrees = temp_fov;
	projection.near = temp_near;
}

render::Camera Camera::get_and_update(glm::u32vec2 extent) noexcept
{
	DEBUG_ASSERT(curr_view.has_value());

	const auto aspect_ratio = static_cast<double>(extent.x) / static_cast<double>(extent.y);
	const auto view_matrix = curr_view->matrix();
	const auto proj_matrix = camera::reverse_z() * projection.matrix(aspect_ratio);

	const auto view_proj_matrix = proj_matrix * view_matrix;
	const auto prev_view_proj_matrix = this->prev_view_proj_matrix.value_or(view_proj_matrix);
	this->prev_view_proj_matrix = view_proj_matrix;

	const auto camera_pos = curr_view->view_position();
	const auto prev_camera_pos = this->prev_camera_pos.value_or(camera_pos);
	this->prev_camera_pos = camera_pos;

	const auto inv_view_proj_matrix = glm::inverse(view_proj_matrix);
	const auto back_projection_matrix = prev_view_proj_matrix * inv_view_proj_matrix;

	return {
		.inv_view_proj = inv_view_proj_matrix,
		.inv_proj = glm::inverse(proj_matrix),
		.prev_view_proj = prev_view_proj_matrix,
		.view_proj = view_proj_matrix,
		.back_proj = back_projection_matrix,
		.view = view_matrix,
		.camera_pos = camera_pos,
		.prev_camera_pos = prev_camera_pos,
	};
}

void PrimaryLight::config_ui() noexcept
{
	ImGui::SliderFloat("Yaw", &light_yaw_deg, 0.0f, 360.0f, "%.2f deg");
	ImGui::SliderFloat("Pitch", &light_pitch_deg, 0.0f, 90.0f, "%.2f deg");
	ImGui::SliderFloat("Size", &light_size_deg, 0.1, 10.0, "%.2f deg", ImGuiSliderFlags_Logarithmic);
	ImGui::ColorEdit3("Color", &light_color.r);
	ImGui::SliderFloat("Intensity", &light_intensity, 0.01f, 100.0f, "%.4g", ImGuiSliderFlags_Logarithmic);
}

render::DirectLight PrimaryLight::get() const noexcept
{
	const auto light_yaw = glm::radians(light_yaw_deg);
	const auto light_pitch = glm::radians(light_pitch_deg);

	const auto direction = glm::vec3(
		glm::cos(light_yaw) * glm::cos(light_pitch),
		glm::sin(light_pitch),
		glm::sin(light_yaw) * glm::cos(light_pitch)
	);

	const auto light = light_color * light_intensity;

	return render::DirectLight{
		.direction = direction,
		.light = light,
		.sin_half_angle = glm::sin(glm::radians(light_size_deg / 2)),
	};
}

void Param::ui(glm::u32vec2 extent) noexcept
{
	camera.update_view(extent);

	if (ImGui::Begin("Render Settings"))
	{
		ImGui::SeparatorText("Light");
		primary_light.config_ui();

		ImGui::SeparatorText("Exposure");
		exposure.config_ui();

		ImGui::SeparatorText("Camera");
		camera.config_ui();
	}
	ImGui::End();
}
