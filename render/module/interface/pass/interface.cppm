///
/// @brief Interface between host and device in rendering
///
export module render.pass.interface;

import glm;
import std.compat;
import vulkan;

export namespace render
{
	///
	/// @brief Camera parameter
	///
	struct Camera
	{
		glm::mat4 inv_view_proj;
		glm::mat4 inv_proj;
		glm::mat4 prev_view_proj;
		glm::mat4 view_proj;
		glm::mat4 back_proj;
		glm::mat4 view;
		glm::vec3 camera_pos;
		glm::vec3 prev_camera_pos;
	};

	///
	/// @brief Directional light parameters
	///
	struct DirectLight
	{
		/// @brief Direction of the light
		glm::vec3 direction;

		/// @brief RGB intensity of the light
		glm::vec3 light;

		/// @brief Sine value of half the angle of the light cone
		float sin_half_angle;
	};

	///
	/// @brief A drawcall for a primitive
	///
	struct PrimitiveDrawcall
	{
		/// @brief Index of the node, used for selecting the correct transform
		uint32_t node_index;

		/// @brief Index of the primitive into global primitives
		uint32_t primitive_index;
	};

	///
	/// @brief A drawcall for an indirect draw, containing both the draw command and the primitive information
	/// @details `draw_command.firstInstance` is used for vertex shader to identify the drawcall and fetch the
	/// `PrimitiveDrawcall` information
	///
	struct IndirectDrawcall
	{
		vk::DrawIndexedIndirectCommand draw_command;
		PrimitiveDrawcall primitive_drawcall;
	};
}
