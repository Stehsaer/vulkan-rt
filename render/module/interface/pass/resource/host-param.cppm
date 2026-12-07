///
/// @brief Manages parameter data from host
///
export module render.pass.resource.host_param;

import common;
import graphics;
import graphics.container.staged_buffer;
import render.pass.auto_exposure;
import render.pass.direct_light;
import render.pass.interface;
import render.util.per_render_state;
import std;
import vulkan;

export namespace render
{
	///
	/// @brief Resources for parameters uploaded from host
	///
	class HostParamResource
	{
	  public:

		///
		/// @brief Create a host parameter resource
		///
		[[nodiscard]]
		static std::expected<HostParamResource, Error> create(const graphics::Context& context) noexcept;

		///
		/// @brief Update the resource with new data without actually uploading to GPU
		///
		[[nodiscard]]
		std::expected<void, Error> update(
			const Camera& camera,
			const ExposureParam& exposure_param,
			const DirectLight& primary_light
		) noexcept;

		///
		/// @brief Upload the data to GPU
		///
		/// @return Buffer memory barriers for the uploaded buffers
		///
		[[nodiscard]]
		std::array<vk::BufferMemoryBarrier2, 3> upload(
			const vk::raii::CommandBuffer& command_buffer
		) const noexcept;

		struct Ref
		{
			// Camera parameter buffer
			graphics::ElementBufferRef<Camera> camera;

			// Exposure parameter buffer
			graphics::ElementBufferRef<ExposureParam> exposure_param;

			// Primary light parameter buffer
			graphics::ElementBufferRef<DirectLight> primary_light;

			const Ref* operator->() const noexcept { return this; }
		};

		///
		/// @brief Get references to the buffers
		///
		/// @return References
		///
		[[nodiscard]]
		Ref ref() const noexcept
		{
			return Ref{
				.camera = camera,
				.exposure_param = exposure_param,
				.primary_light = primary_light,
			};
		}

		Ref operator->() const noexcept { return ref(); }

	  private:

		graphics::StagedBuffer<Camera> camera;
		graphics::StagedBuffer<ExposureParam> exposure_param;
		graphics::StagedBuffer<DirectLight> primary_light;

		explicit HostParamResource(
			graphics::StagedBuffer<Camera> camera,
			graphics::StagedBuffer<ExposureParam> exposure_param,
			graphics::StagedBuffer<DirectLight> primary_light
		) :
			camera(std::move(camera)),
			exposure_param(std::move(exposure_param)),
			primary_light(std::move(primary_light))
		{}

	  public:

		HostParamResource(const HostParamResource&) = delete;
		HostParamResource(HostParamResource&&) = default;
		HostParamResource& operator=(const HostParamResource&) = delete;
		HostParamResource& operator=(HostParamResource&&) = default;
	};

}
