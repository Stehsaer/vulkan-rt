module graphics.render_sched;

namespace graphics
{
	std::expected<RenderImageHandle, Error> RenderPlan::add_image(
		const Context& context [[maybe_unused]],
		const RenderImageDescription& desc
	) noexcept
	{
		/*===== Check =====*/

		// Empty image check
		if (desc.size.x == 0 || desc.size.y == 0)
			return Error(
				"Can't create an image with 0 size at any dimension",
				std::format("Requesting invalid size {}", desc.size)
			);

		// Mip count check
		if (desc.mip_count == 0) return Error("Can't create an image with no mip levels");
		if (const auto max = std::bit_width(std::max(desc.size.x, desc.size.y));
			std::cmp_greater(desc.mip_count, max))
		{
			return Error(
				"Too many mip levels",
				std::format(
					"Requesting {} mip levels beyond maximum of {} levels given size of {}",
					desc.mip_count,
					max,
					desc.size
				)
			);
		}

		if (desc.format == vk::Format::eUndefined)
			return Error("Can't create an image with undefined format");

		/*===== Add =====*/

		const RenderImageHandle id = images.size();
		images.emplace_back(desc);  // NOTE: may be internally rewinded by `add_pair`
		return id;
	}

	std::expected<RenderAttachmentHandle, Error> RenderPlan::add_ext_attachment(
		const Context& context [[maybe_unused]],
		const RenderExternalImageDescription& desc
	) noexcept
	{
		/*===== Check =====*/

		if (desc.post.layout == vk::ImageLayout::eUndefined)
			return Error(
				"Undefined post-layout for external image",
				"Using undefined as post-layout discards the content and is not supported"
			);

		if (desc.format == vk::Format::eUndefined)
			return Error("Can't add an external image with undefined format");

		/*===== Add =====*/

		const RenderImageHandle image_handle = images.size();
		const RenderImageViewHandle view_handle = view_map.size();
		const uint32_t index = views.size();

		images.emplace_back(std::pair(desc, view_handle));
		views.emplace_back(image_handle);
		view_map.emplace_back(index);

		return RenderAttachmentHandle{.image = image_handle, .view = view_handle};
	}

	std::expected<RenderAttachmentHandle, Error> RenderPlan::add_attachment(
		const Context& context,
		const RenderImageDescription& desc
	) noexcept
	{
		const auto image_result = add_image(context, desc);
		if (!image_result)
		{
			return image_result.error().forward(
				"Create image failed",
				std::format(
					"Create image '{}' (format={}, size={}, level={}) failed",
					desc.name,
					desc.format,
					desc.size,
					desc.mip_count
				)
			);
		}

		const auto view_result = add_view(context, *image_result);
		if (!view_result)
		{
			images.pop_back();  // Pop image
			return view_result.error()
				.forward("Create view failed", std::format("Create view for image '{}' failed", desc.name));
		}

		return RenderAttachmentHandle{.image = *image_result, .view = *view_result};
	}

	std::expected<RenderImageViewHandle, Error> RenderPlan::add_view(
		const Context& context [[maybe_unused]],
		const RenderImageViewDescription& desc
	) noexcept
	{
		/*===== Check =====*/

		// Bound Check
		if (desc.image.id() >= images.size()) [[unlikely]]
		{
			return Error(
				"Image ID out of bound",
				std::format(
					"Given image ID #{} goes out of current bound of {} images",
					desc.image.id(),
					images.size()
				)
			);
		}

		const auto& metadata = images[desc.image.id()];

		// External image Check
		if (std::holds_alternative<std::pair<RenderExternalImageDescription, RenderImageViewHandle>>(
				metadata
			)) [[unlikely]]
		{
			return Error(
				"Can't create a view to an external image",
				std::format(
					"Image '{}' is external",
					std::get<std::pair<RenderExternalImageDescription, RenderImageViewHandle>>(metadata)
						.first.name
				)
			);
		}

		// Parameter Check
		const auto& image = std::get<RenderImageDescription>(metadata);

		if (desc.level_count == 0) [[unlikely]]
		{
			return Error(
				"Can't create an image view with no mip levels",
				std::format("Creating an image view of image '{}' without mip level", image.name)
			);
		}

		// Level range check
		if (desc.base_level + desc.level_count > image.mip_count) [[unlikely]]
		{
			return Error(
				"Level range out of bound",
				std::format(
					"Specified level range [{}, {}] for image '{}' exceeds total levels of {}",
					desc.base_level,
					desc.base_level + desc.level_count - 1,
					image.name,
					image.mip_count
				)
			);
		}

		/*===== Add =====*/

		const RenderImageViewHandle view_id = view_map.size();

		// Look up in cache, dedup
		if (const auto find = view_lookup.find(desc); find != view_lookup.end())
		{
			view_map.emplace_back(find->second);
		}
		else
		{
			const uint32_t index = views.size();
			views.emplace_back(desc);
			view_map.emplace_back(index);
			view_lookup.emplace(desc, index);
		}

		return view_id;
	}

	std::expected<RenderImageViewHandle, Error> RenderPlan::add_view(
		const Context& context,
		RenderImageHandle image
	) noexcept
	{
		/*===== Check =====*/

		// Bound check
		if (image.id() >= images.size()) [[unlikely]]
		{
			return Error(
				"Image ID out of bound",
				std::format("Given image ID #{} goes out of current bound {}", image.id(), images.size())
			);
		}

		const auto& metadata = images[image.id()];

		// External image check
		if (std::holds_alternative<std::pair<RenderExternalImageDescription, RenderImageViewHandle>>(
				metadata
			)) [[unlikely]]
		{
			return Error(
				"Can't create a view to an external image",
				std::format(
					"Image '{}' is external",
					std::get<std::pair<RenderExternalImageDescription, RenderImageViewHandle>>(metadata)
						.first.name
				)
			);
		}

		const auto& desc = std::get<RenderImageDescription>(metadata);
		return add_view(context, {.image = image, .base_level = 0, .level_count = desc.mip_count});
	}

	std::expected<RenderPassHandle, Error> RenderPlan::add_pass(
		const Context& context [[maybe_unused]],
		const RenderPassDescription& desc
	) noexcept
	{
		static constexpr auto HOST_USAGES = std::to_array({
			vk::AccessFlagBits2::eHostRead,
			vk::AccessFlagBits2::eHostReadKHR,
			vk::AccessFlagBits2::eHostWrite,
			vk::AccessFlagBits2::eHostWriteKHR,
		});

		std::vector<RenderImageLevelUsage> usages;
		std::flat_set<std::tuple<RenderImageHandle, uint32_t, bool>> occupied;

		for (const auto& [view, usage] : desc.usages)
		{
			// Index OOB check
			if (view.id() >= view_map.size()) [[unlikely]]
			{
				return Error(
					"View index out of bound",
					std::format("View index #{} exceeds total views of {}", view.id(), views.size())
				);
			}

			// Usage check
			if (usage.usage == vk::ImageUsageFlags{}) [[unlikely]]
			{
				return Error("Missing usage flag", "At least 1 flag-bit must be set");
			}

			// Host usage
			if (std::ranges::any_of(HOST_USAGES, [flag = usage.access](const auto bit) {
					return static_cast<bool>(bit & flag);
				})) [[unlikely]]
			{
				return Error("Host usages are not supported");
			}

			// Undefined layout
			if (usage.layout == vk::ImageLayout::eUndefined) [[unlikely]]
			{
				return Error("Layout can't be undefined", "Image layout can't be undefined for any image");
			}

			const auto view_slot_index = view_map[view.id()];
			const auto view_desc = views[view_slot_index];

			if (std::holds_alternative<RenderImageHandle>(view_desc))
			{
				const auto image = std::get<RenderImageHandle>(view_desc);
				const auto& metadata =
					std::get<std::pair<RenderExternalImageDescription, RenderImageViewHandle>>(
						images[image.id()]
					)
						.first;

				if (usage.prev_frame) [[unlikely]]
				{
					return Error(
						"Using prev-frame external images is not supported",
						std::format("Using prev-frame external image '{}'", metadata.name)
					);
				}

				if (occupied.contains(std::make_tuple(image, 0, false)))
				{
					return Error(
						"Duplicated usage",
						std::format("Usage of external image '{}' already exists", metadata.name)
					);
				}

				occupied.emplace(image, 0, false);
				usages.emplace_back(image, 0, usage);
			}
			else
			{
				const auto [image, base_level, level_count] = std::get<RenderImageViewDescription>(view_desc);
				const auto& metadata = std::get<RenderImageDescription>(images[image.id()]);

				for (const auto level : std::views::iota(base_level, base_level + level_count))
				{
					if (occupied.contains(std::make_tuple(image, level, usage.prev_frame)))
					{
						return Error(
							"Duplicated usage",
							std::format(
								"Usage of internal image '{}' (@level={},prev_frame={}) already exists",
								metadata.name,
								level,
								usage.prev_frame
							)
						);
					}

					occupied.emplace(image, level, usage.prev_frame);
					usages.emplace_back(image, level, usage);
				}
			}
		}

		/*===== Add =====*/

		const RenderPassHandle id = passes.size();
		passes.emplace_back(desc.name, std::move(usages));
		return id;
	}
}
