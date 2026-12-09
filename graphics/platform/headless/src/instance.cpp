module graphics.platform.headless;

import graphics.platform.common;

namespace graphics
{
	std::expected<HeadlessInstance, Error> HeadlessInstance::create(
		const InstanceProperty& instance_property,
		const InstanceFeature& instance_feature
	) noexcept
	{
		auto library_result = load_vulkan_library();
		if (!library_result) return library_result.error();
		auto library = std::move(*library_result);

		auto dyn_func_ptr_result = get_vulkan_dyn_func(*library);
		if (!dyn_func_ptr_result) return dyn_func_ptr_result.error();
		auto context = vk::raii::Context(*dyn_func_ptr_result);

		auto instance_result = platform::create_instance(context, instance_property, instance_feature);
		if (!instance_result) return instance_result.error().forward("Create vulkan instance failed");
		auto [instance, feature] = std::move(*instance_result);

		return HeadlessInstance(std::move(library), std::move(context), std::move(instance), feature);
	}
}
