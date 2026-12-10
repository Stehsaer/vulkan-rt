export module render.model:tlas;

import :model;
import common;
import glm;
import graphics;
import std;
import vulkan;

export namespace render
{
	///
	/// @brief Tlas object
	///
	class Tlas
	{
	  public:

		///
		/// @brief Build a TLAS from model and node transforms
		///
		/// @param context Graphics context
		/// @param model Model instance
		/// @param transforms Node transform matrix array
		/// @return Built TLAS or error
		///
		static std::expected<Tlas, Error> build(
			const graphics::Context& context,
			const Model& model,
			std::span<const glm::mat4> transforms
		) noexcept;

		// TODO: update TLAS

		operator vk::AccelerationStructureKHR() const noexcept { return tlas; }

	  private:

		graphics::ArrayBuffer<vk::AccelerationStructureInstanceKHR> instance_buffer;
		graphics::Buffer tlas_buffer;
		vk::raii::AccelerationStructureKHR tlas;

		explicit Tlas(
			graphics::ArrayBuffer<vk::AccelerationStructureInstanceKHR> instance_buffer,
			graphics::Buffer tlas_buffer,
			vk::raii::AccelerationStructureKHR tlas
		) :
			instance_buffer(std::move(instance_buffer)),
			tlas_buffer(std::move(tlas_buffer)),
			tlas(std::move(tlas))
		{}

	  public:

		Tlas(const Tlas&) = delete;
		Tlas(Tlas&&) = default;
		Tlas& operator=(const Tlas&) = delete;
		Tlas& operator=(Tlas&& other) noexcept
		{
			// `tlas` is allocated on `tlas_buffer`, so destroy in reverse declaration order before moving
			if (this != &other)
			{
				this->~Tlas();
				std::construct_at(this, std::move(other));
			}
			return *this;
		}
	};
}
