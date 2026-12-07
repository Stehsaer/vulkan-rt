#include "common/test-macro.hpp"
#include "vulkan/common/context.hpp"
#include "vulkan/platform/headless/device.hpp"
#include "vulkan/platform/headless/instance.hpp"

#include <doctest.h>
#include <utility>

static void test_create(
	const graphics::InstanceFeature& instance_feature,
	const graphics::DeviceFeature& device_config
) noexcept
{
	auto instance_result = graphics::HeadlessInstance::create(graphics::InstanceProperty{}, instance_feature);
	EXPECT_SUCCESS(instance_result);
	auto instance = std::move(*instance_result);

	auto device_result = graphics::HeadlessDevice::create(instance, device_config);
	EXPECT_SUCCESS(device_result);
	auto device = std::move(*device_result);
}

TEST_CASE("No validation layer")
{
	const auto instance_feature = graphics::InstanceFeature{.validation = false};
	const auto device_config = graphics::DeviceFeature();

	test_create(instance_feature, device_config);
}

TEST_CASE("Validation layer")
{
	const auto instance_feature = graphics::InstanceFeature{.validation = true};
	const auto device_config = graphics::DeviceFeature();

	test_create(instance_feature, device_config);
}
