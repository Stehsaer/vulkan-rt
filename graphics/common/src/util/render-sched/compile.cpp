module;

#include "common/lambda.hpp"
#include <libassert/assert.hpp>

module graphics.render_sched;

import graphics;

namespace graphics
{
	using namespace sched_detail;

	// Util
	namespace
	{
		[[nodiscard]]
		bool is_write(const vk::AccessFlags2& access) noexcept
		{
			constexpr auto WRITE_ACCESS_FLAGS = std::to_array({
				vk::AccessFlagBits2::eShaderWrite,
				vk::AccessFlagBits2::eShaderWriteKHR,
				vk::AccessFlagBits2::eColorAttachmentWrite,
				vk::AccessFlagBits2::eColorAttachmentWriteKHR,
				vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
				vk::AccessFlagBits2::eDepthStencilAttachmentWriteKHR,
				vk::AccessFlagBits2::eTransferWrite,
				vk::AccessFlagBits2::eTransferWriteKHR,
				vk::AccessFlagBits2::eMemoryWrite,
				vk::AccessFlagBits2::eMemoryWriteKHR,
				vk::AccessFlagBits2::eShaderStorageWrite,
				vk::AccessFlagBits2::eShaderStorageWriteKHR,
				vk::AccessFlagBits2::eVideoDecodeWriteKHR,
				vk::AccessFlagBits2::eVideoEncodeWriteKHR,
				vk::AccessFlagBits2::eShaderTileAttachmentWriteQCOM,
				vk::AccessFlagBits2::eTransformFeedbackWriteEXT,
				vk::AccessFlagBits2::eTransformFeedbackCounterWriteEXT,
				vk::AccessFlagBits2::eCommandPreprocessWriteEXT,
				vk::AccessFlagBits2::eCommandPreprocessWriteNV,
				vk::AccessFlagBits2::eAccelerationStructureWriteKHR,
				vk::AccessFlagBits2::eAccelerationStructureWriteNV,
				vk::AccessFlagBits2::eMicromapWriteEXT,
				vk::AccessFlagBits2::eOpticalFlowWriteNV,
				vk::AccessFlagBits2::eDataGraphWriteARM,
				vk::AccessFlagBits2::eMemoryDecompressionWriteEXT,
			});

			constexpr auto WRITE_ACCESS_FLAG_MASK =
				std::ranges::fold_left(WRITE_ACCESS_FLAGS, vk::AccessFlags2(), std::bit_or());

			return static_cast<bool>(WRITE_ACCESS_FLAG_MASK & access);
		}

		[[nodiscard]]
		bool is_read(const vk::AccessFlags2& access) noexcept
		{
			constexpr auto READ_ACCESS_FLAGS = std::to_array({
				vk::AccessFlagBits2::eIndirectCommandRead,
				vk::AccessFlagBits2::eIndirectCommandReadKHR,
				vk::AccessFlagBits2::eIndexRead,
				vk::AccessFlagBits2::eIndexReadKHR,
				vk::AccessFlagBits2::eVertexAttributeRead,
				vk::AccessFlagBits2::eVertexAttributeReadKHR,
				vk::AccessFlagBits2::eUniformRead,
				vk::AccessFlagBits2::eUniformReadKHR,
				vk::AccessFlagBits2::eInputAttachmentRead,
				vk::AccessFlagBits2::eInputAttachmentReadKHR,
				vk::AccessFlagBits2::eShaderRead,
				vk::AccessFlagBits2::eShaderReadKHR,
				vk::AccessFlagBits2::eColorAttachmentRead,
				vk::AccessFlagBits2::eColorAttachmentReadKHR,
				vk::AccessFlagBits2::eDepthStencilAttachmentRead,
				vk::AccessFlagBits2::eDepthStencilAttachmentReadKHR,
				vk::AccessFlagBits2::eTransferRead,
				vk::AccessFlagBits2::eTransferReadKHR,
				vk::AccessFlagBits2::eHostRead,
				vk::AccessFlagBits2::eHostReadKHR,
				vk::AccessFlagBits2::eMemoryRead,
				vk::AccessFlagBits2::eMemoryReadKHR,
				vk::AccessFlagBits2::eShaderSampledRead,
				vk::AccessFlagBits2::eShaderSampledReadKHR,
				vk::AccessFlagBits2::eShaderStorageRead,
				vk::AccessFlagBits2::eShaderStorageReadKHR,
				vk::AccessFlagBits2::eVideoDecodeReadKHR,
				vk::AccessFlagBits2::eSamplerHeapReadEXT,
				vk::AccessFlagBits2::eResourceHeapReadEXT,
				vk::AccessFlagBits2::eVideoEncodeReadKHR,
				vk::AccessFlagBits2::eShaderTileAttachmentReadQCOM,
				vk::AccessFlagBits2::eTransformFeedbackCounterReadEXT,
				vk::AccessFlagBits2::eConditionalRenderingReadEXT,
				vk::AccessFlagBits2::eCommandPreprocessReadEXT,
				vk::AccessFlagBits2::eCommandPreprocessReadNV,
				vk::AccessFlagBits2::eFragmentShadingRateAttachmentReadKHR,
				vk::AccessFlagBits2::eShadingRateImageReadNV,
				vk::AccessFlagBits2::eAccelerationStructureReadKHR,
				vk::AccessFlagBits2::eAccelerationStructureReadNV,
				vk::AccessFlagBits2::eFragmentDensityMapReadEXT,
				vk::AccessFlagBits2::eColorAttachmentReadNoncoherentEXT,
				vk::AccessFlagBits2::eDescriptorBufferReadEXT,
				vk::AccessFlagBits2::eInvocationMaskReadHUAWEI,
				vk::AccessFlagBits2::eShaderBindingTableReadKHR,
				vk::AccessFlagBits2::eMicromapReadEXT,
				vk::AccessFlagBits2::eOpticalFlowReadNV,
				vk::AccessFlagBits2::eDataGraphReadARM,
				vk::AccessFlagBits2::eMemoryDecompressionReadEXT,
			});

			constexpr auto READ_ACCESS_FLAG_MASK =
				std::ranges::fold_left(READ_ACCESS_FLAGS, vk::AccessFlags2(), std::bit_or());

			return static_cast<bool>(READ_ACCESS_FLAG_MASK & access);
		}
	}

	std::pair<bool, bool> RenderImageAccess::rw() const noexcept
	{
		return {is_read(access), is_write(access)};
	}

	std::pair<bool, bool> RenderImageUsage::rw() const noexcept
	{
		return {is_read(access), is_write(access)};
	}

	// Metadata
	namespace
	{
		///
		/// @brief Usage of a specific level in an internal image
		///
		struct ImageLevelUsage
		{
			std::flat_map<RenderPassHandle, RenderImageAccess> curr_usage = {};
			std::flat_map<RenderPassHandle, RenderImageAccess> next_usage = {};
		};

		///
		/// @brief Active range of an image.
		/// @details `end` is exclusive. e.g. `begin = 1, end = 3` means the image is active in pass 1 and 2
		///
		struct ActiveRange
		{
			uint32_t begin, end;
		};

		///
		/// @brief Collected metadata for an internal image
		///
		struct InternalImageMetadata : public RenderImageDescription
		{
			vk::ImageUsageFlags usage;

			std::vector<ImageLevelUsage> level_usages;

			explicit InternalImageMetadata(RenderImageDescription desc) :
				RenderImageDescription(std::move(desc)),
				level_usages(mip_count)
			{}

			///
			/// @brief Add usage to the image
			///
			void add_usage(
				RenderPassHandle pass,
				uint32_t level,
				const RenderImageUsage& image_usage
			) noexcept
			{
				auto& level_usage = level_usages.at(level);
				(image_usage.prev_frame ? level_usage.next_usage : level_usage.curr_usage)
					.emplace(pass, image_usage);
				usage |= image_usage.usage;
			}

			///
			/// @brief Check if the image has valid usage
			///
			[[nodiscard]]
			std::expected<void, Error> check(
				const graphics::Context& context,
				std::span<const RenderPassDescriptionResolved> passes
			) const noexcept;

			///
			/// @brief Get active range of the image
			///
			/// @param pass_count Total pass count
			/// @return Active range `[begin, end)`. Returns `(0, pass_count)` if no usages are found
			///
			[[nodiscard]]
			ActiveRange active_range(uint32_t pass_count) const noexcept;

			///
			/// @brief Check if the image has cross-frame usage
			///
			[[nodiscard]]
			bool cross_frame() const noexcept
			{
				return !std::ranges::all_of(
					level_usages | std::views::transform(&ImageLevelUsage::next_usage),
					MEM_FN_LAMBDA(empty)
				);
			}

			InternalImageMetadata(const InternalImageMetadata&) = delete;
			InternalImageMetadata(InternalImageMetadata&&) = default;
			InternalImageMetadata& operator=(const InternalImageMetadata&) = delete;
			InternalImageMetadata& operator=(InternalImageMetadata&&) = default;
		};

		///
		/// @brief Collected metadata for an external image
		///
		struct ExternalImageMetadata : public RenderExternalImageDescription
		{
			RenderImageViewHandle view;
			std::flat_map<RenderPassHandle, RenderImageAccess> curr_usage;

			void add_usage(RenderPassHandle pass, const RenderImageUsage& image_usage) noexcept
			{
				curr_usage.emplace(pass, image_usage);
			}

			explicit ExternalImageMetadata(RenderExternalImageDescription desc, RenderImageViewHandle view) :
				RenderExternalImageDescription(std::move(desc)),
				view(view)
			{}
		};

		using ImageMetadata = std::variant<ExternalImageMetadata, InternalImageMetadata>;
	}

	// Gather & Check
	namespace
	{
		///
		/// @brief Gather image metadata
		///
		[[nodiscard]]
		std::vector<ImageMetadata> gather_metadata(
			std::span<const RenderPlan::ImageMetadata> images,
			std::span<const RenderPassDescriptionResolved> passes
		) noexcept
		{
			// Transform to metadata
			auto metadata_list =
				images
				| std::views::transform([](const auto& image) -> ImageMetadata {
					  if (std::holds_alternative<RenderImageDescription>(image))
					  {
						  return InternalImageMetadata(std::get<RenderImageDescription>(image));
					  }
					  else
					  {
						  const auto& [desc, view] =
							  std::get<std::pair<RenderExternalImageDescription, RenderImageViewHandle>>(
								  image
							  );
						  return ExternalImageMetadata(desc, view);
					  }
				  })
				| std::ranges::to<std::vector>();

			for (const auto& [pass_idx, pass] : std::views::enumerate(passes))
			{
				for (const auto& usage : pass.usages)
				{
					auto& metadata = metadata_list.at(usage.image.id());
					if (std::holds_alternative<InternalImageMetadata>(metadata))
						std::get<InternalImageMetadata>(metadata)
							.add_usage(pass_idx, usage.level, usage.usage);
					else
						std::get<ExternalImageMetadata>(metadata).add_usage(pass_idx, usage.usage);
				}
			}

			return metadata_list;
		}

		std::expected<void, Error> InternalImageMetadata::check(
			const graphics::Context& context,
			std::span<const RenderPassDescriptionResolved> passes
		) const noexcept
		{
			const auto prop_result = context.phy_device.getImageFormatProperties(
				format,
				vk::ImageType::e2D,
				vk::ImageTiling::eOptimal,
				usage == vk::ImageUsageFlags{} ? vk::ImageUsageFlagBits::eTransferDst : usage
			);

			// Unsupported format / vulkan error
			if (!prop_result)
			{
				if (prop_result.error() == vk::Result::eErrorFormatNotSupported)
					return Error(
						"Image format unsupported by device",
						std::format(
							"Image '{}' with format '{}' and inferred usage '{}' is not supported by device",
							name,
							format,
							usage
						)
					);
				else
					return Error::from(prop_result);
			}

			const auto prop = *prop_result;

			// Extent check
			if (size.x > prop.maxExtent.width || size.y > prop.maxExtent.height)
			{
				return Error(
					"Image too large",
					std::format(
						"Image '{}' has size {} exceeding limit of {}",
						name,
						size,
						glm::u32vec2(prop.maxExtent.width, prop.maxExtent.height)
					)
				);
			}

			// Mipmap level check for internal ones
			if (level_usages.size() > prop.maxMipLevels)
			{
				return Error(
					"Image has too many mip level",
					std::format(
						"Image '{}' has {} levels, exceeding limit of {}",
						name,
						level_usages.size(),
						prop.maxMipLevels
					)
				);
			}

			for (const auto& [level_idx, level] : std::views::enumerate(level_usages))
			{
				// Producer check
				if (level.curr_usage.empty() && !level.next_usage.empty())
				{
					return Error(
						"Image is used across frame without producer",
						std::format(
							"Image '{}' level #{} is used in the next frame, but has no producer "
							"in current frame",
							name,
							level_idx
						)
					);
				}

				// First usage must be WRITE
				if (!level.curr_usage.empty() && !is_write(level.curr_usage.begin()->second.access))
				{
					return Error(
						"Image is read before it is written by any pass",
						std::format(
							"Image '{}' level #{} is read by pass '{}' before it is written",
							name,
							level_idx,
							passes[level.curr_usage.begin()->first.id()].name
						)
					);
				}

				// Next frame write check
				for (const auto& [pass, usage] : level.next_usage)
				{
					if (is_write(usage.access))
					{
						return Error(
							"Image is not allowed to be written in the next frame",
							std::format(
								"Image '{}' level #{} is written by pass '{}' in the next frame",
								name,
								level_idx,
								passes[pass.id()].name
							)
						);
					}
				}
			}

			return {};
		}

		///
		/// @brief Check image metadata list
		///
		[[nodiscard]]
		std::expected<void, Error> check_images(
			const Context& context,
			std::span<const ImageMetadata> metadata_list,
			std::span<const RenderPassDescriptionResolved> passes
		) noexcept
		{
			for (const auto& metadata : metadata_list)
			{
				if (std::holds_alternative<InternalImageMetadata>(metadata))
				{
					const auto check_result =
						std::get<InternalImageMetadata>(metadata).check(context, passes);
					if (!check_result) return check_result;
				}
			}

			return {};
		}
	}

	// Allocate
	namespace
	{
		///
		/// @brief Describe property of an internal image or image slot
		///
		struct InternalImageProperty
		{
			glm::u32vec2 size;
			vk::Format format;
			uint32_t mip_count = 1;

			InternalImageProperty(const InternalImageMetadata& metadata) :
				size(metadata.size),
				format(metadata.format),
				mip_count(metadata.mip_count)
			{}

			auto operator<=>(const InternalImageProperty& other) const noexcept
			{
				return std::tie(size.x, size.y, format, mip_count)
					<=> std::tie(other.size.x, other.size.y, other.format, other.mip_count);
			}

			InternalImageProperty(const InternalImageProperty&) = default;
			InternalImageProperty(InternalImageProperty&&) = default;
			InternalImageProperty& operator=(const InternalImageProperty&) = default;
			InternalImageProperty& operator=(InternalImageProperty&&) = default;
		};

		///
		/// @brief Metadata for an internal image slot
		///
		struct InternalImageSlotMetadata
		{
			InternalImageProperty property;
			vk::ImageUsageFlags usage;
			std::vector<ImageLevelUsage> level_usages;

			/// @brief Images mapped to this slot
			std::flat_set<RenderImageHandle> mapped_images;

			void add(RenderImageHandle handle, const InternalImageMetadata& metadata) noexcept;

			void optimize_usage() noexcept;

			///
			/// @brief Generate barriers for the slot
			///
			/// @param slot_index Index of the current slot
			/// @param barriers List of pass barrier list. Must have size of exactly `pass_count + 1`
			///
			void generate_barriers(
				uint32_t slot_index,
				std::span<std::vector<RenderPassMetadata::Barrier>> barriers
			) const noexcept;

			///
			/// @brief Check if the slot has cross-frame usage
			///
			[[nodiscard]]
			bool cross_frame() const noexcept
			{
				return !std::ranges::all_of(
					level_usages | std::views::transform(&ImageLevelUsage::next_usage),
					MEM_FN_LAMBDA(empty)
				);
			}

			explicit InternalImageSlotMetadata(const InternalImageProperty& property) :
				property(property),
				level_usages(property.mip_count)
			{}

			InternalImageSlotMetadata(const InternalImageSlotMetadata&) = delete;
			InternalImageSlotMetadata(InternalImageSlotMetadata&&) = default;
			InternalImageSlotMetadata& operator=(const InternalImageSlotMetadata&) = delete;
			InternalImageSlotMetadata& operator=(InternalImageSlotMetadata&&) = default;
		};

		///
		/// @brief State for an internal image slot during allocation
		///
		struct InternalImageSlotState
		{
			InternalImageSlotMetadata metadata;

			/// @brief Latest end
			uint32_t end;
		};

		///
		/// @brief Metadata for an external slot
		///
		struct ExternalImageSlotMetadata
		{
			vk::Format format;

			/// @brief Usage before runtime starts
			RenderImageAccess pre;

			/// @brief Usage after runtime ends
			RenderImageAccess post;

			std::flat_map<RenderPassHandle, RenderImageAccess> curr_usage;

			RenderImageHandle mapped_image;
			RenderImageViewHandle mapped_view;

			void optimize_usage() noexcept;

			///
			/// @brief Generate barriers for the slot
			///
			/// @param slot_index Index of the current slot
			/// @param barriers List of pass barrier list. Must have size of exactly `pass_count + 1`
			///
			void generate_barriers(
				uint32_t slot_index,
				std::span<std::vector<RenderPassMetadata::Barrier>> barriers
			) const noexcept;

			explicit ExternalImageSlotMetadata(
				RenderImageHandle image,
				const ExternalImageMetadata& metadata
			) :
				format(metadata.format),
				pre(metadata.pre),
				post(metadata.post),
				curr_usage(metadata.curr_usage),
				mapped_image(image),
				mapped_view(metadata.view)
			{}

			ExternalImageSlotMetadata(const ExternalImageSlotMetadata&) = delete;
			ExternalImageSlotMetadata(ExternalImageSlotMetadata&&) = default;
			ExternalImageSlotMetadata& operator=(const ExternalImageSlotMetadata&) = delete;
			ExternalImageSlotMetadata& operator=(ExternalImageSlotMetadata&&) = default;
		};

		using ImageSlotMetadata = std::variant<InternalImageSlotMetadata, ExternalImageSlotMetadata>;

		struct AllocateResult
		{
			/// @brief Allocated slot instances
			std::vector<ImageSlotMetadata> slots;
			std::vector<uint32_t> image_to_slot;
		};

		struct RenderImageRangeCache
		{
			RenderImageHandle handle;
			ActiveRange range;
		};

		///
		/// @brief Allocate slots for images
		///
		[[nodiscard]]
		AllocateResult allocate_slots(
			std::span<const ImageMetadata> metadata_list,
			uint32_t pass_count
		) noexcept
		{
			/* 1. Split internal images by required property */

			std::flat_map<InternalImageProperty, std::vector<RenderImageRangeCache>> sorted_internal_images;
			for (const auto [image_idx, metadata] : std::views::enumerate(metadata_list))
				if (std::holds_alternative<InternalImageMetadata>(metadata))
				{
					const auto& internal_image = std::get<InternalImageMetadata>(metadata);
					sorted_internal_images[internal_image]
						.emplace_back(image_idx, internal_image.active_range(pass_count));
				}

			/* 2. Sort internal images based on begin of active range */

			for (auto& images : std::views::values(sorted_internal_images))
				std::ranges::sort(images, std::ranges::less(), [](const auto& cache) {
					return cache.range.begin;
				});

			/* 3. Allocate internal images */
			// NOTE: using greedy algorithm

			std::flat_map<InternalImageProperty, std::vector<InternalImageSlotMetadata>> internal_slots;

			for (const auto& [property, images] : std::views::as_const(sorted_internal_images))
			{
				std::vector<InternalImageSlotState> slot_states;
				const auto sort_fn = [&slot_states](uint32_t x, uint32_t y) {
					return slot_states[x].end > slot_states[y].end;
				};

				// Note: `InternalImageSlotState::end` will be modified inplace. Reinsert the index upon
				// update to get correct results
				std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(sort_fn)> slot_queue(sort_fn);

				for (const auto& [handle, range] : images)
				{
					if (
						slot_states.empty()                                   /* No slots available */
						|| slot_states.at(slot_queue.top()).end > range.begin /* All slots in use */
					)
					{
						// Add a new slot
						auto slot = InternalImageSlotMetadata(property);
						slot.add(handle, std::get<InternalImageMetadata>(metadata_list[handle.id()]));

						const uint32_t slot_idx = slot_states.size();
						slot_states.emplace_back(std::move(slot), range.end);
						slot_queue.push(slot_idx);
					}
					else
					{
						// Use the first slot available
						const auto slot_idx = slot_queue.top();
						auto& slot = slot_states.at(slot_idx);
						slot_queue.pop();

						slot.metadata
							.add(handle, std::get<InternalImageMetadata>(metadata_list[handle.id()]));
						slot.end = range.end;
						slot_queue.emplace(slot_idx);
					}
				}

				internal_slots.emplace(
					property,
					std::vector<InternalImageSlotMetadata>(
						std::from_range,
						slot_states
							| std::views::as_rvalue
							| std::views::transform(&InternalImageSlotState::metadata)
					)
				);
			}

			/* 4. Collect internal slots and append external slots */

			std::vector<ImageSlotMetadata> slots;

			// NOTE: `internal_slots` is no longer valid after this loop
			for (auto& slot_list : std::views::values(internal_slots))
				slots.append_range(std::views::as_rvalue(slot_list));

			// Add external slots as-is
			for (const auto& [image_idx, metadata] : std::views::enumerate(metadata_list))
				if (std::holds_alternative<ExternalImageMetadata>(metadata))
					slots.emplace_back(
						ExternalImageSlotMetadata(image_idx, std::get<ExternalImageMetadata>(metadata))
					);

			/* 5. Calculate image-to-slot mappings */

			std::vector<uint32_t> mappings(metadata_list.size());
			for (const auto& [slot_idx, slot] : std::views::enumerate(slots))
			{
				if (std::holds_alternative<InternalImageSlotMetadata>(slot))
				{
					for (const auto image : std::get<InternalImageSlotMetadata>(slot).mapped_images)
						mappings.at(image.id()) = slot_idx;
				}
				else
				{
					mappings.at(std::get<ExternalImageSlotMetadata>(slot).mapped_image.id()) = slot_idx;
				}
			}

			return {.slots = std::move(slots), .image_to_slot = std::move(mappings)};
		}

		ActiveRange InternalImageMetadata::active_range(uint32_t pass_count) const noexcept
		{
			std::optional<uint32_t> start;

			auto non_empty_levels = level_usages
				| std::views::filter([](const auto& level) { return !level.curr_usage.empty(); });

			// Summarize start
			for (const auto& level : non_empty_levels)
			{
				start = start.has_value()
					? std::min(*start, level.curr_usage.begin()->first.id())
					: level.curr_usage.begin()->first.id();
			}

			// No usage, return full usage as placeholder
			if (!start) return {.begin = 0, .end = pass_count};

			if (!cross_frame())  // No next-frame usage
			{
				std::optional<uint32_t> end;

				for (const auto& level : non_empty_levels)
				{
					end = end.has_value()
						? std::max(*end, level.curr_usage.rbegin()->first.id())
						: level.curr_usage.rbegin()->first.id();
				}

				DEBUG_ASSERT(end.has_value());

				return {.begin = *start, .end = *end + 1};
			}
			else  // With next-frame usage
			{
				return {.begin = *start, .end = pass_count};
			}
		}

		void InternalImageSlotMetadata::add(
			RenderImageHandle handle,
			const InternalImageMetadata& metadata
		) noexcept
		{
			usage |= metadata.usage;
			for (const auto [dst, src] : std::views::zip(level_usages, metadata.level_usages))
			{
				dst.curr_usage.insert_range(std::sorted_unique, src.curr_usage);
				dst.next_usage.insert_range(std::sorted_unique, src.next_usage);
			}

			mapped_images.emplace(handle);
		}
	}

	// Optimize
	namespace
	{
		///
		/// @brief Optimize level usage by merging consecutive reads with matching layout
		///
		void optimize_level_usage(std::flat_map<RenderPassHandle, RenderImageAccess>& usage) noexcept
		{
			std::vector<std::pair<RenderPassHandle, RenderImageAccess>> optimized;

			for (const auto [pass_idx, access] : std::views::as_const(usage))
			{
				if (optimized.empty())
				{
					optimized.emplace_back(pass_idx, access);
				}
				else
				{
					auto& last = optimized.back().second;

					// Merge when non-write & layout matches
					if (access.layout == last.layout && !is_write(access.access) && !is_write(last.access))
					{
						last.stage |= access.stage;
						last.access |= access.access;
					}
					else
					{
						optimized.emplace_back(pass_idx, access);
					}
				}
			}

			usage = optimized | std::ranges::to<std::flat_map>();
		}

		void InternalImageSlotMetadata::optimize_usage() noexcept
		{
			for (auto& level : level_usages)
			{
				optimize_level_usage(level.curr_usage);
				optimize_level_usage(level.next_usage);
			}
		}

		void ExternalImageSlotMetadata::optimize_usage() noexcept
		{
			optimize_level_usage(curr_usage);
		}
	}

	// Generate
	namespace
	{
		void InternalImageSlotMetadata::generate_barriers(
			uint32_t slot_index,
			std::span<std::vector<RenderPassMetadata::Barrier>> barriers
		) const noexcept
		{
			const auto aspect = aspect_of_format(property.format);

			for (const auto& [level_idx, level] : std::views::enumerate(level_usages))
			{
				for (const auto [pass, access] : level.curr_usage)
				{
					barriers[pass.id()].emplace_back(
						RenderPassMetadata::Barrier{
							.access = access,
							.aspects = aspect,
							.slot_index = slot_index,
							.level = static_cast<uint32_t>(level_idx),
							.prev_frame = false,
						}
					);
				}

				for (const auto [pass, access] : level.next_usage)
				{
					barriers[pass.id()].emplace_back(
						RenderPassMetadata::Barrier{
							.access = access,
							.aspects = aspect,
							.slot_index = slot_index,
							.level = static_cast<uint32_t>(level_idx),
							.prev_frame = true,
						}
					);
				}
			}
		}

		void ExternalImageSlotMetadata::generate_barriers(
			uint32_t slot_index,
			std::span<std::vector<RenderPassMetadata::Barrier>> barriers
		) const noexcept
		{
			const auto aspect = aspect_of_format(format);

			for (const auto [pass, access] : curr_usage)
			{
				barriers[pass.id()].emplace_back(
					RenderPassMetadata::Barrier{
						.access = access,
						.aspects = aspect,
						.slot_index = slot_index,
						.level = 0,
						.prev_frame = false,
					}
				);
			}

			barriers.back().emplace_back(
				RenderPassMetadata::Barrier{
					.access = post,
					.aspects = aspect,
					.slot_index = slot_index,
					.level = 0,
					.prev_frame = false,
				}
			);
		}

		///
		/// @brief Generate slot metadata for a slot
		///
		[[nodiscard]]
		RenderImageSlotMetadata generate_slot_metadata(const ImageSlotMetadata& metadata) noexcept
		{
			if (std::holds_alternative<InternalImageSlotMetadata>(metadata))
			{
				const auto& internal = std::get<InternalImageSlotMetadata>(metadata);

				return RenderImageSlotMetadata::Internal{
					.mapped_image = internal.mapped_images,
					.format = internal.property.format,
					.usage = internal.usage,
					.extent = internal.property.size,
					.levels = internal.property.mip_count,
					.require_clear = internal.cross_frame(),
				};
			}
			else
			{
				const auto& external = std::get<ExternalImageSlotMetadata>(metadata);

				return RenderImageSlotMetadata::External{
					.image_handle = external.mapped_image,
					.view_handle = external.mapped_view,
					.pre_access = external.pre,
					.post_access = external.post,
				};
			}
		}

		///
		/// @brief Generate pass metadata
		///
		/// @return Returns `(passes, final_pass)`
		///
		[[nodiscard]]
		std::pair<std::vector<RenderPassMetadata>, std::vector<RenderPassMetadata::Barrier>>
		generate_pass_metadata(
			std::span<const ImageSlotMetadata> metadata_list,
			std::span<const RenderPassDescriptionResolved> passes
		) noexcept
		{
			std::vector<std::vector<RenderPassMetadata::Barrier>> pass_barriers(passes.size() + 1);

			// Generate barriers and gather
			for (const auto& [slot_idx, metadata] : std::views::enumerate(metadata_list))
				std::visit(
					[slot_idx, &pass_barriers](const auto& metadata) {
						metadata.generate_barriers(slot_idx, pass_barriers);
					},
					metadata
				);

			// Collect

			auto pass_metadata =
				std::views::zip_transform(
					[](const RenderPassDescriptionResolved& pass,
					   const std::vector<RenderPassMetadata::Barrier>& barriers) {
						return RenderPassMetadata{
							.name = pass.name,
							.image_usages = pass.usages,
							.barriers = barriers,
						};
					},
					passes,
					pass_barriers
				)
				| std::ranges::to<std::vector>();

			return {std::move(pass_metadata), std::move(pass_barriers.back())};
		}

		[[nodiscard]]
		std::vector<RenderImageMetadata> generate_image_metadata(
			std::span<const uint32_t> mapping,
			std::span<const ImageMetadata> metadata_list
		) noexcept
		{
			const auto ctor = [](const ImageMetadata& metadata, uint32_t slot) {
				return RenderImageMetadata{
					.name = std::visit([](const auto& metadata) { return metadata.name; }, metadata),
					.slot = slot,
				};
			};

			return std::views::zip_transform(ctor, metadata_list, mapping) | std::ranges::to<std::vector>();
		}
	}

	std::expected<RenderSchedule, Error> RenderPlan::compile(const Context& context) const noexcept
	{
		// Gather
		auto image_metadata_list = gather_metadata(images, passes);

		// Check
		if (const auto result = check_images(context, image_metadata_list, passes); !result)
			return result.error();

		// Allocate
		auto [slot_metadata_list, image_mapping] = allocate_slots(image_metadata_list, passes.size());

		// Optimize
		for (auto& metadata : slot_metadata_list) std::visit(MEM_FN_LAMBDA(optimize_usage), metadata);

		// Generate metadata

		auto [render_pass_metadata_list, final_barriers] = generate_pass_metadata(slot_metadata_list, passes);

		return RenderSchedule{
			.image_slots = slot_metadata_list
				| std::views::transform(generate_slot_metadata)
				| std::ranges::to<std::vector>(),
			.images = generate_image_metadata(image_mapping, image_metadata_list),
			.view_slots = std::vector<RenderImageViewSlotMetadata>(std::from_range, views),
			.views = view_map
				| std::views::transform([](uint32_t slot) { return RenderImageViewMetadata{.slot = slot}; })
				| std::ranges::to<std::vector>(),
			.passes = std::move(render_pass_metadata_list),
			.final_barriers = std::move(final_barriers),
		};
	}
}
