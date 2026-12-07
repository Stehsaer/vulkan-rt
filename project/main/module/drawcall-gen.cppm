///
/// @brief Drawcall generator for rendering
///
export module main.drawcall_gen;

import glm;
import render.model;
import render.pass.interface;
import render.util.per_render_state;
import std;

///
/// @brief Drawcall generator
/// @details
/// - Generate drawcalls for different render modes based on model instance and transform matrix
/// - All return vectors uses polymorphic allocators
///
export class DrawcallGenerator
{
  public:

	struct Result
	{
		render::PerRenderState<std::pmr::vector<render::PrimitiveDrawcall>> drawcalls;
		std::pmr::vector<glm::mat4> transforms;
	};

	///
	/// @brief Execute the computation (Pure CPU side)
	///
	/// @param model Model instance
	/// @param model_transform Transform of the root node
	/// @return Drawcall data
	///
	[[nodiscard]]
	Result compute(const render::Model& model, glm::mat4 model_transform) noexcept;

	DrawcallGenerator() :
		memory_resource(std::make_unique<std::pmr::unsynchronized_pool_resource>())
	{}

  private:

	std::unique_ptr<std::pmr::unsynchronized_pool_resource> memory_resource;

  public:

	DrawcallGenerator(const DrawcallGenerator&) = delete;
	DrawcallGenerator(DrawcallGenerator&&) = default;
	DrawcallGenerator& operator=(const DrawcallGenerator&) = delete;
	DrawcallGenerator& operator=(DrawcallGenerator&&) = default;
};
