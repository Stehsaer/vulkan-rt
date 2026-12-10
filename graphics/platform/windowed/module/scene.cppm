module;

#include <SDL3/SDL_events.h>

///
/// @brief General scene utility
/// @details
/// Automates swapchain & frame management, namely sync, acquire and submission.
///
/// ### Usage
/// - Create a class inheriting `graphics::Scene`
/// - Create a `graphics::SceneRenderResource` inside the class
/// - Implement interfaces
/// - Call `graphics::Scene::render` with correct parameters
///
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

	///
	/// @brief Resource for scene rendering. Create one in the derived scene class
	///
	class SceneRenderResource
	{
	  public:

		///
		/// @brief Create a scene render resource
		///
		/// @param frame_inflight Total frame count. It's highly recommended to keep this consistent across
		/// the scene
		///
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
		SceneRenderResource& operator=(SceneRenderResource&& other) noexcept
		{
			// `frame_resource` holds command buffers allocated from `command_pool`, so destroy in reverse order
			if (this != &other)
			{
				this->~SceneRenderResource();
				std::construct_at(this, std::move(other));
			}
			return *this;
		}
	};

	///
	/// @brief Scene class. Inherit the class and implement the interfaces. See usages
	///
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

		///
		/// @brief Querys if the class requires a full refresh regardless of no extent change
		///
		/// @return `true` to force refresh
		///
		[[nodiscard]]
		virtual bool should_force_refresh() noexcept = 0;

		///
		/// @brief On refresh callback. Typically it will recreate some resources.
		///
		[[nodiscard]]
		virtual std::expected<void, Error> on_refresh(
			const graphics::Context& context,
			vk::Format swapchain_format,
			glm::u32vec2 swapchain_extent
		) noexcept = 0;

		///
		/// @brief SDL event callback
		///
		virtual void on_event(const SDL_Event& event) noexcept = 0;

		///
		/// @brief Logic callback. Typically it runs UI and game logic etc.
		///
		[[nodiscard]]
		virtual std::expected<void, Error> on_logic(
			const graphics::Context& context,
			glm::u32vec2 extent
		) noexcept = 0;

		///
		/// @brief Prepare callback. Typically it prepares for resources to render, e.g. bind resources and
		/// write uniform staging buffers
		///
		[[nodiscard]]
		virtual std::expected<void, Error> on_prepare(
			const graphics::Context& context,
			glm::u32vec2 extent
		) noexcept = 0;

		///
		/// @brief Render callback. Typically it runs the render logic
		///
		/// @param swapchain Swapchain image and image view
		///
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
