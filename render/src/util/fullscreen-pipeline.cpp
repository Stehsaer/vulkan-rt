module;

#include "shader/fullscreen.hpp"

module render.util.fullscreen;

import graphics.shader;

namespace render::fullscreen
{
	std::expected<vk::raii::ShaderModule, Error> get_vertex_shader(const vk::raii::Device& device) noexcept
	{
		return graphics::create_shader(device, shader::fullscreen);
	}
}
