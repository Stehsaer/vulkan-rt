module;

#include "common/lambda.hpp"
#include <libassert/assert.hpp>
#include <vulkan/vulkan.h>

module graphics.render_sched;

import container.linked_struct;
import graphics;
import graphics.command_runner;
import util.unpack;

namespace graphics
{
	using namespace sched_detail;

	struct FrameCreateImpl
	{
		using Frame = RenderRuntime::Frame;

		static std::expected<std::pair<Frame::ImageSlots, Frame::ImageSlotState>, Error> create_image_slots(
			const Context& context,
			const RenderSchedule& schedule,
			uint32_t frame_idx
		) noexcept
		{
			Frame::ImageSlots slots;
			Frame::ImageSlotState slot_states;

			for (const auto& [slot_idx, slot] : std::views::enumerate(schedule.image_slots))
			{
				if (slot.is_external())
				{
					slots.emplace_back(vk::Image(nullptr));  // Placeholder for linking
					slot_states.emplace(std::pair(slot_idx, 0), RenderImageAccess::undefined);
				}
				else
				{
					const auto& internal = slot.internal();

					const auto create_info = vk::ImageCreateInfo{
						.imageType = vk::ImageType::e2D,
						.format = internal.format,
						.extent = {.width = internal.extent.x, .height = internal.extent.y, .depth = 1},
						.mipLevels = internal.levels,
						.arrayLayers = 1,
						.usage = internal.require_clear
							? (internal.usage | vk::ImageUsageFlagBits::eTransferDst)
							: internal.usage,
					};

					auto image_result = context.allocator.create_image(create_info, MemoryUsage::GpuOnly);
					if (!image_result)
					{
						return image_result.error().forward(
							"Create image failed",
							std::format("Create image slot #{} failed", slot_idx)
						);
					}
					auto image = std::move(*image_result);

					/* Set Debug Name */

					if (context.instance_feature.debug_util)
					{
						const auto ref_names =
							internal.mapped_image
							| std::views::transform([&schedule](const auto handle) -> std::string_view {
								  return schedule.images.at(handle.id()).name;
							  })
							| std::views::join_with('/')
							| std::ranges::to<std::string>();

						const auto name = std::format("{} (#{})", ref_names, frame_idx);

						const auto info = vk::DebugUtilsObjectNameInfoEXT{
							.objectType = vk::ObjectType::eImage,
							// No idea for any safer ways to get the 64bit handle :-(
							.objectHandle = reinterpret_cast<uint64_t>(static_cast<VkImage>(*image)),
							.pObjectName = name.c_str(),
						};

						if (const auto result = context.device.setDebugUtilsObjectNameEXT(info); !result)
						{
							return Error::from(result).forward(
								"Set debug object name failed",
								std::format("Set debug object name failed for image slot #{}", slot_idx)
							);
						}
					}

					slots.emplace_back(std::move(image));

					for (const auto& level : std::views::iota(0_u32, internal.levels))
						slot_states.emplace(std::pair(slot_idx, level), RenderImageAccess::undefined);
				}
			}

			return std::pair(std::move(slots), std::move(slot_states));
		}

		static std::expected<Frame::ViewSlots, Error> create_view_slots(
			const Context& context,
			const RenderSchedule& schedule,
			const Frame::ImageSlots& image_slots,
			uint32_t frame_index
		) noexcept
		{
			Frame::ViewSlots views;
			for (const auto& [view_idx, view] : std::views::enumerate(schedule.view_slots))
			{
				if (view.is_external())
				{
					views.emplace_back(vk::ImageView(nullptr));  // Placeholder for linking
				}
				else
				{
					/* Gather Info */

					const auto& view_info = view.internal();
					const auto image_info = schedule.images.at(view_info.image.id());
					const auto image_slot_info = schedule.image_slots.at(image_info.slot);

					if (image_slot_info.is_external()) [[unlikely]]
						return Error("Internal error");

					auto& slot = image_slots.at(image_info.slot);
					if (!std::holds_alternative<graphics::Image>(slot)) return Error("Internal error");

					/* Create View */

					const vk::Image img = std::get<graphics::Image>(slot);
					const auto format = image_slot_info.internal().format;

					const auto subresource = vk::ImageSubresourceRange{
						.aspectMask = aspect_of_format(format),
						.baseMipLevel = view_info.base_level,
						.levelCount = view_info.level_count,
						.baseArrayLayer = 0,
						.layerCount = 1,
					};

					const auto create_info = vk::ImageViewCreateInfo{
						.image = img,
						.viewType = vk::ImageViewType::e2D,
						.format = format,
						.subresourceRange = subresource,
					};

					auto view_result = context.device.createImageView(create_info);
					if (!view_result)
					{
						return Error::from(view_result)
							.forward(
								"Create image view failed",
								std::format(
									"Create view slot #{} (ref image '{}') failed",
									view_idx,
									image_info.name
								)
							);
					}
					auto view = std::move(*view_result);

					/* Set Debug Name */

					if (context.instance_feature.debug_util)
					{
						const auto name = std::format("View of {} (#{})", image_info.name, frame_index);

						const auto info = vk::DebugUtilsObjectNameInfoEXT{
							.objectType = vk::ObjectType::eImageView,
							// No idea for any safer ways to get the 64bit handle :-(
							.objectHandle = reinterpret_cast<uint64_t>(static_cast<VkImageView>(*view)),
							.pObjectName = name.c_str(),
						};

						if (const auto result = context.device.setDebugUtilsObjectNameEXT(info); !result)
						{
							return Error::from(result).forward(
								"Set debug object name failed",
								std::format("Set debug object name failed for view slot #{}", view_idx)
							);
						}
					}

					views.emplace_back(std::move(view));
				}
			}

			return views;
		}

		static std::expected<void, Error> clear_frame(
			const Context& context,
			const RenderSchedule& schedule,
			Frame& frame
		) noexcept
		{
			auto runner_result = CommandRunner::create(context);
			if (!runner_result) return runner_result.error().forward("Create command runner failed");
			const auto runner = std::move(*runner_result);

			auto images_require_clear = schedule.image_slots
				| std::views::enumerate
				| std::views::filter(ENUMERATE_LAMBDA(x, !x.is_external() && x.internal().require_clear));

			const auto pre_barriers =
				images_require_clear
				| std::views::transform([&frame](uint32_t slot_idx, const auto& metadata) {
					  const auto& internal_slot = metadata.internal();

					  const auto subresource = vk::ImageSubresourceRange{
						  .aspectMask = aspect_of_format(internal_slot.format),
						  .baseMipLevel = 0,
						  .levelCount = internal_slot.levels,
						  .baseArrayLayer = 0,
						  .layerCount = 1,
					  };

					  return vk::ImageMemoryBarrier2{
						  .srcStageMask = {},
						  .srcAccessMask = {},
						  .dstStageMask = vk::PipelineStageFlagBits2::eTransfer,
						  .dstAccessMask = vk::AccessFlagBits2::eTransferWrite,
						  .oldLayout = vk::ImageLayout::eUndefined,
						  .newLayout = vk::ImageLayout::eTransferDstOptimal,
						  .srcQueueFamilyIndex = vk::QueueFamilyIgnored,
						  .dstQueueFamilyIndex = vk::QueueFamilyIgnored,
						  .image = std::get<graphics::Image>(frame.slots.at(slot_idx)),
						  .subresourceRange = subresource,
					  };
				  } | util::tuple_args)
				| std::ranges::to<std::vector>();

			const auto clear_result = runner.run(context, [&](const vk::raii::CommandBuffer& cmd_buffer) {
				cmd_buffer.pipelineBarrier2(vk::DependencyInfo().setImageMemoryBarriers(pre_barriers));

				for (const auto& [slot_idx, metadata] : images_require_clear)
				{
					const auto& internal_slot = metadata.internal();

					const vk::Image img = std::get<graphics::Image>(frame.slots.at(slot_idx));
					const auto subresource = vk::ImageSubresourceRange{
						.aspectMask = aspect_of_format(internal_slot.format),
						.baseMipLevel = 0,
						.levelCount = internal_slot.levels,
						.baseArrayLayer = 0,
						.layerCount = 1,
					};

					if (aspect_of_format(internal_slot.format) & vk::ImageAspectFlagBits::eColor)
					{
						cmd_buffer.clearColorImage(
							img,
							vk::ImageLayout::eTransferDstOptimal,
							vk::ClearColorValue(0.0f, 0.0f, 0.0f, 0.0f),
							subresource
						);
					}
					else
					{
						cmd_buffer.clearDepthStencilImage(
							img,
							vk::ImageLayout::eTransferDstOptimal,
							vk::ClearDepthStencilValue(0.0f, 0),
							subresource
						);
					}

					for (const auto level : std::views::iota(0_u32, internal_slot.levels))
						frame.slot_states.at(std::pair(slot_idx, level)) = RenderImageAccess{
							.stage = vk::PipelineStageFlagBits2::eTransfer,
							.access = vk::AccessFlagBits2::eTransferWrite,
							.layout = vk::ImageLayout::eTransferDstOptimal,
						};
				}
			});

			if (!clear_result) return clear_result.error().forward("Clear images failed");

			return {};
		}

		static std::expected<Frame, Error> create(
			const Context& context,
			const RenderSchedule& schedule,
			uint32_t frame_index
		) noexcept
		{
			auto image_slots_result = FrameCreateImpl::create_image_slots(context, schedule, frame_index);
			if (!image_slots_result) return image_slots_result.error();
			auto [slots, slot_states] = std::move(*image_slots_result);

			auto view_slots_result =
				FrameCreateImpl::create_view_slots(context, schedule, slots, frame_index);
			if (!view_slots_result) return view_slots_result.error();
			auto view_slots = std::move(*view_slots_result);

			auto query_pool = context.device.createQueryPool({
				.queryType = vk::QueryType::eTimestamp,
				.queryCount = static_cast<uint32_t>(schedule.passes.size() + 1),
			});
			if (!query_pool) return Error::from(query_pool);

			auto frame = Frame{
				.slots = std::move(slots),
				.slot_states = std::move(slot_states),
				.view_slots = std::move(view_slots),
				.has_query = false,
				.query_pool = std::move(*query_pool),
			};

			if (const auto result = FrameCreateImpl::clear_frame(context, schedule, frame); !result)
				return result.error();

			return frame;
		}
	};

	std::expected<RenderRuntime, Error> RenderRuntime::create(
		const Context& context,
		const RenderSchedule& schedule,
		uint32_t frame_count
	) noexcept
	{
		if (frame_count < 2) [[unlikely]]
			return Error(
				"Too few frames in-flight",
				"Requires at least 2 frames in-flight to support cross-frame usage"
			);

		auto frames_result =
			std::views::iota(0_u32, frame_count)
			| std::views::transform([&context, &schedule](uint32_t idx) {
				  return FrameCreateImpl::create(context, schedule, idx);
			  })
			| Error::collect();

		if (!frames_result) [[unlikely]]
			return frames_result.error().forward("Create frames failed");

		auto frames = std::move(*frames_result) | util::Cycle<Frame>::into;

		return RenderRuntime(std::move(frames), schedule, context.instance_feature.debug_util);
	}

	std::expected<void, Error> RenderRuntime::cycle() noexcept
	{
		if (state.tag() != State::Done) [[unlikely]]
			return Error("Invalid state", "Cycle after finalizing a frame and before render starts");

		for (auto& image : frames.current().slots)
			if (std::holds_alternative<vk::Image>(image)) image = vk::Image(nullptr);
		for (auto& view : frames.current().view_slots)
			if (std::holds_alternative<vk::ImageView>(view)) view = vk::ImageView(nullptr);

		frames.cycle();
		state = StateRecord::from<State::Idle>();

		return {};
	}

	std::expected<void, Error> RenderRuntime::link_external(
		RenderImageHandle id,
		const AttachmentView& attachment
	) noexcept
	{
		if (state.tag() != State::Idle) [[unlikely]]
			return Error("Invalid state", "Link external images before render starts and after cycling");

		auto& curr = frames.current();

		if (id.id() >= schedule.images.size()) [[unlikely]]
		{
			return Error(
				"Image ID out of bound",
				std::format("Linking image #{} out of bound of {} images", id.id(), schedule.images.size())
			);
		}

		const auto& metadata = schedule.images.at(id.id());
		const auto& slot = schedule.image_slots.at(metadata.slot);

		if (!slot.is_external()) [[unlikely]]
		{
			return Error(
				"Not an external image",
				std::format(
					"Linking image '{}' which is not an external image",
					schedule.images.at(id.id()).name
				)
			);
		}

		const auto [view_handle, pre_access] =
			std::tie(slot.external().view_handle, slot.external().pre_access);
		const auto& view_metadata = schedule.views.at(view_handle.id());

		auto& image_slot = curr.slots.at(metadata.slot);
		auto& slot_state = curr.slot_states.at(std::pair(metadata.slot, 0));
		auto& view_slot = curr.view_slots.at(view_metadata.slot);

		DEBUG_ASSERT(std::holds_alternative<vk::Image>(image_slot));
		DEBUG_ASSERT(std::holds_alternative<vk::ImageView>(view_slot));

		auto& ext_slot = std::get<vk::Image>(image_slot);
		auto& ext_view = std::get<vk::ImageView>(view_slot);

		ext_slot = attachment.image;
		ext_view = attachment.view;
		slot_state = pre_access;

		return {};
	}

	std::expected<void, Error> RenderRuntime::begin_render(
		const vk::raii::CommandBuffer& command_buffer,
		bool enable_query
	) noexcept
	{
		if (state.tag() != State::Idle) [[unlikely]]
			return Error("Invalid state", "Finalize previous frame before starting the next frame");

		auto& current_frame = frames.current();

		// Check external image
		for (
			const auto& [slot_idx, slot] : current_frame.slots | std::views::as_const | std::views::enumerate
		)
		{
			if (std::holds_alternative<vk::Image>(slot))
				if (std::get<vk::Image>(slot) == nullptr)
				{
					const auto& slot_metadata = schedule.image_slots.at(slot_idx);
					const auto image_handle = slot_metadata.external().image_handle;
					const auto& image_metadata = schedule.images.at(image_handle.id());

					return Error(
						"External image not linked",
						std::format("External image '{}' not linked", image_metadata.name)
					);
				}
		}

		current_frame.has_query = enable_query;
		command_buffer.resetQueryPool(current_frame.query_pool, 0, schedule.passes.size() + 1);
		state = StateRecord::from<State::Rendering>(0);

		return {};
	}

	std::expected<void, Error> RenderRuntime::begin_pass(
		const vk::raii::CommandBuffer& command_buffer,
		RenderPassHandle pass_handle
	) noexcept
	{
		if (state.tag() != State::Rendering) [[unlikely]]
			return Error("Invalid state", "Start rendering before starting any pass");

		if (pass_handle.id() >= schedule.passes.size()) [[unlikely]]
		{
			return Error(
				"Invalid pass id",
				std::format(
					"Starting pass #{}, while only {} passes exist in total. Check if the ID is already out "
					"of its original scope.",
					pass_handle.id(),
					schedule.passes.size()
				)
			);
		}

		if (pass_handle.id() != state.get<State::Rendering>()) [[unlikely]]
		{
			const auto next_pass = state.get<State::Rendering>();

			if (next_pass == schedule.passes.size())
			{
				return Error(
					"Pass out of order",
					std::format(
						"Starting pass '{}', expecting to finalize next",
						schedule.passes.at(pass_handle.id()).name
					)
				);
			}
			else
			{
				return Error(
					"Pass out of order",
					std::format(
						"Starting pass '{}', expecting next pass to be '{}' instead",
						schedule.passes.at(pass_handle.id()).name,
						schedule.passes.at(state.get<State::Rendering>()).name
					)
				);
			}
		}

		state = StateRecord::from<State::Rendering>(pass_handle.id() + 1);
		run_barriers(command_buffer, pass_handle.id());

		if (enable_debug_marker)
		{
			const auto label_info = vk::DebugUtilsLabelEXT{
				.pLabelName = schedule.passes.at(pass_handle.id()).name.c_str(),
			};
			if (pass_handle.id() != 0) command_buffer.endDebugUtilsLabelEXT();
			command_buffer.beginDebugUtilsLabelEXT(label_info);
		}

		if (frames.current().has_query)
		{
			command_buffer.writeTimestamp2(
				vk::PipelineStageFlagBits2::eBottomOfPipe,
				frames.current().query_pool,
				pass_handle.id()
			);
		}

		return {};
	}

	std::expected<void, Error> RenderRuntime::finalize_render(
		const vk::raii::CommandBuffer& command_buffer
	) noexcept
	{
		if (state.tag() != State::Rendering) [[unlikely]]
		{
			return Error("Invalid state", "Finalize rendering after render starts");
		}

		if (state.get<State::Rendering>() != schedule.passes.size()) [[unlikely]]
		{
			return Error(
				"Pass out of order",
				std::format(
					"Finalizing render, but passes not eariler than #{} are not executed yet",
					state.get<State::Rendering>()
				)
			);
		}

		if (enable_debug_marker) command_buffer.endDebugUtilsLabelEXT();
		if (frames.current().has_query)
		{
			command_buffer.writeTimestamp2(
				vk::PipelineStageFlagBits2::eBottomOfPipe,
				frames.current().query_pool,
				schedule.passes.size()
			);
		}

		state = StateRecord::from<State::Done>();
		run_barriers(command_buffer, schedule.passes.size());

		return {};
	}

	vk::Image RenderRuntime::operator[](RenderImageHandle id) const noexcept
	{
		auto& curr = frames.current();
		DEBUG_ASSERT(id.id() < schedule.images.size(), "Image ID out of bound");

		const auto slot_index = schedule.images.at(id.id()).slot;
		const auto& slot = curr.slots.at(slot_index);

		return std::visit([](const auto& obj) { return static_cast<vk::Image>(obj); }, slot);
	}

	vk::ImageView RenderRuntime::operator[](RenderImageViewHandle id) const noexcept
	{
		auto& curr = frames.current();
		DEBUG_ASSERT(id.id() < schedule.views.size(), "Image view ID out of bound");

		const auto view_slot_index = schedule.views.at(id.id()).slot;
		const auto& view_slot = curr.view_slots.at(view_slot_index);

		return std::visit([](const auto& obj) { return static_cast<vk::ImageView>(obj); }, view_slot);
	}

	vk::Image RenderRuntime::operator[](RenderPrevFrameTag, RenderImageHandle id) const noexcept
	{
		auto& prev = frames.prev();
		DEBUG_ASSERT(id.id() < schedule.images.size(), "Image ID out of bound");

		const auto slot_index = schedule.images.at(id.id()).slot;
		const auto& slot = prev.slots.at(slot_index);

		return std::visit([](const auto& obj) { return static_cast<vk::Image>(obj); }, slot);
	}

	vk::ImageView RenderRuntime::operator[](RenderPrevFrameTag, RenderImageViewHandle id) const noexcept
	{
		auto& prev = frames.prev();
		DEBUG_ASSERT(id.id() < schedule.views.size(), "Image view ID out of bound");

		const auto view_slot_index = schedule.views.at(id.id()).slot;
		const auto& view_slot = prev.view_slots.at(view_slot_index);

		return std::visit([](const auto& obj) { return static_cast<vk::ImageView>(obj); }, view_slot);
	}

	void RenderRuntime::run_barriers(const vk::raii::CommandBuffer& command_buffer, uint32_t idx) noexcept
	{
		const auto& barriers =
			idx == schedule.passes.size() ? schedule.final_barriers : schedule.passes.at(idx).barriers;

		if (cache.size() < barriers.size()) cache.resize(barriers.size() * 2);

		for (const auto [cache_entry, barrier] : std::views::zip(cache, barriers))
		{
			const auto img = std::visit(
				[](const auto& obj) { return static_cast<vk::Image>(obj); },
				(barrier.prev_frame ? frames.prev() : frames.current()).slots.at(barrier.slot_index)
			);

			auto& state =
				(barrier.prev_frame ? frames.prev() : frames.current())
					.slot_states.at(std::pair(barrier.slot_index, barrier.level));

			DEBUG_ASSERT(img != nullptr, "External image not linked", barrier.slot_index);

			const auto subresource = vk::ImageSubresourceRange{
				.aspectMask = barrier.aspects,
				.baseMipLevel = barrier.level,
				.levelCount = 1,
				.baseArrayLayer = 0,
				.layerCount = 1,
			};

			cache_entry = {
				.srcStageMask = state.stage,
				.srcAccessMask = state.access,
				.dstStageMask = barrier.access.stage,
				.dstAccessMask = barrier.access.access,
				.oldLayout = state.layout,
				.newLayout = barrier.access.layout,
				.srcQueueFamilyIndex = vk::QueueFamilyIgnored,
				.dstQueueFamilyIndex = vk::QueueFamilyIgnored,
				.image = img,
				.subresourceRange = subresource,
			};

			state = barrier.access;
		}

		const auto dep_info = vk::DependencyInfo().setImageMemoryBarriers(
			{static_cast<uint32_t>(barriers.size()), cache.data()}
		);

		command_buffer.pipelineBarrier2(dep_info);
	}

	std::expected<std::optional<std::pmr::vector<uint64_t>>, Error> RenderRuntime::query_time(
		std::pmr::memory_resource& memory_resource
	) const noexcept
	{
		if (state.tag() != State::Idle) [[unlikely]]
		{
			return Error(
				"Invalid state",
				"Must query the time before render starts and after frames are cycled"
			);
		}

		if (!frames.current().has_query) return std::nullopt;

		std::pmr::vector<uint64_t> raw_results(schedule.passes.size() + 1, &memory_resource);
		if (const auto result = frames.current().query_pool.getResults(
				0,
				schedule.passes.size() + 1,
				raw_results.size() * sizeof(uint64_t),
				raw_results.data(),
				sizeof(uint64_t),
				vk::QueryResultFlagBits::eWait | vk::QueryResultFlagBits::e64
			);
			result != vk::Result::eSuccess)
			return Error::from(result);

		std::pmr::vector<uint64_t> results(schedule.passes.size(), &memory_resource);
		results.assign_range(
			raw_results | std::views::pairwise_transform([](auto begin, auto end) { return end - begin; })
		);

		return results;
	}
}
