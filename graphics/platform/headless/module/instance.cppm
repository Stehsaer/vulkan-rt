export module graphics.platform.headless:instance;

import :library;
import common;
import graphics;
import std;

export namespace graphics
{
	///
	/// @brief Headless instance for off-screen rendering
	///
	class HeadlessInstance
	{
	  public:

		///
		/// @brief Create a headless instance
		///
		/// @param instance_property Instance property option
		/// @param instance_feature Instance feature option
		/// @return Headless instance or error
		///
		[[nodiscard]]
		static std::expected<HeadlessInstance, Error> create(
			const InstanceProperty& instance_property,
			const InstanceFeature& instance_feature
		) noexcept;

	  private:

		VulkanLibrary vulkan_loader;
		vk::raii::Context context;
		std::unique_ptr<vk::raii::Instance> instance;
		InstanceFeature feature;

		explicit HeadlessInstance(
			VulkanLibrary vulkan_loader,
			vk::raii::Context context,
			vk::raii::Instance instance,
			InstanceFeature feature
		) :
			vulkan_loader(std::move(vulkan_loader)),
			context(std::move(context)),
			instance(std::make_unique<vk::raii::Instance>(std::move(instance))),
			feature(feature)
		{}

		struct View
		{
			const vk::raii::Instance& instance;
			InstanceFeature feature;

			auto operator->() const noexcept { return this; }
		};

	  public:

		View operator->() const noexcept
		{
			return {
				.instance = *instance,
				.feature = feature,
			};
		}

		HeadlessInstance(const HeadlessInstance&) = delete;
		HeadlessInstance(HeadlessInstance&&) = default;
		HeadlessInstance& operator=(const HeadlessInstance&) = delete;
		HeadlessInstance& operator=(HeadlessInstance&& other) noexcept
		{
			// `instance` is destroyed via `vulkan_loader`, so destroy in reverse declaration order
			if (this != &other)
			{
				this->~HeadlessInstance();
				std::construct_at(this, std::move(other));
			}
			return *this;
		}
	};
}
