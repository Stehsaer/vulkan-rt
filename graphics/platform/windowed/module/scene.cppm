module;

#include <SDL3/SDL_events.h>

export module graphics.platform.windowed:scene;

import common;
import container.cycle;
import graphics;
import std;
import vulkan;

import :device;
import :instance;
import :swapchain;

export namespace graphics
{
	struct SceneRenderOption
	{
		size_t fence_timeout_ms = 5000;
		size_t acquire_timeout_ms = 5000;
	};

	class SceneRenderResource
	{
	  public:

		[[nodiscard]]
		static std::expected<SceneRenderResource, Error> create(
			const graphics::Context& context,
			uint32_t frame_inflight,
			SceneRenderOption option = {}
		) noexcept;

	  private:

		struct FrameResource
		{
			vk::raii::Semaphore image_available;
			vk::raii::Fence draw_fence;
			vk::raii::CommandBuffer command_buffer;

			static std::expected<FrameResource, Error> create(
				const Context& context,
				vk::raii::CommandBuffer command_buffer
			) noexcept;
		};

		SceneRenderOption option;
		vk::raii::CommandPool command_pool;
		util::Cycle<FrameResource> frame_resource;
		std::vector<vk::raii::Semaphore> render_complete_semaphores;

		explicit SceneRenderResource(
			SceneRenderOption option,
			vk::raii::CommandPool command_pool,
			util::Cycle<FrameResource> frame_resource
		) :
			option(option),
			command_pool(std::move(command_pool)),
			frame_resource(std::move(frame_resource))
		{}

		friend class Scene;

	  public:

		SceneRenderResource(const SceneRenderResource&) = delete;
		SceneRenderResource(SceneRenderResource&&) = default;
		SceneRenderResource& operator=(const SceneRenderResource&) = delete;
		SceneRenderResource& operator=(SceneRenderResource&&) = default;
	};

	class Scene
	{
	  public:

		virtual ~Scene() = default;
		Scene() = default;

	  protected:

		std::expected<void, Error> render(
			const WindowedInstance& instance,
			const WindowedDevice& device,
			SwapchainContext& swapchain,
			SceneRenderResource& resource
		) noexcept;

	  private:

		[[nodiscard]]
		virtual bool should_force_refresh() noexcept = 0;

		[[nodiscard]]
		virtual std::expected<void, Error> on_refresh(
			const graphics::Context& context,
			vk::Format swapchain_format,
			glm::u32vec2 swapchain_extent
		) noexcept = 0;

		virtual void on_event(const SDL_Event& event) noexcept = 0;

		[[nodiscard]]
		virtual std::expected<void, Error> on_logic(
			const graphics::Context& context,
			glm::u32vec2 extent
		) noexcept = 0;

		[[nodiscard]]
		virtual std::expected<void, Error> on_prepare(
			const graphics::Context& context,
			glm::u32vec2 extent
		) noexcept = 0;

		[[nodiscard]]
		virtual std::expected<void, Error> on_render(
			const vk::raii::CommandBuffer& command_buffer,
			glm::u32vec2 extent,
			AttachmentView swapchain
		) noexcept = 0;

		friend class SceneRenderer;

	  public:

		Scene(const Scene&) = delete;
		Scene(Scene&&) = default;
		Scene& operator=(const Scene&) = delete;
		Scene& operator=(Scene&&) = default;
	};
}
