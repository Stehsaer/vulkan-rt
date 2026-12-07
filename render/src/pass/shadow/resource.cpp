module render.pass.shadow;

namespace render
{
	std::expected<ShadowResource, Error> ShadowResource::create(
		const graphics::Context& context,
		graphics::RenderPlan& plan,
		glm::u32vec2 full_extent,
		uint32_t denoise_pass_count
	) noexcept
	{
		const auto half_extent = (full_extent + 1_u32) / 2_u32;

		const auto init_sample = plan.add_attachment(
			context,
			{.name = "Shadow.InitialSample", .size = half_extent, .format = TEMP_FORMAT}
		);
		const auto spatial_mean = plan.add_attachment(
			context,
			{.name = "Shadow.SpatialMean", .size = half_extent, .format = TEMP_FORMAT}
		);
		const auto spatial_stddev = plan.add_attachment(
			context,
			{.name = "Shadow.SpatialStddev", .size = half_extent, .format = TEMP_FORMAT}
		);
		const auto filtered_spatial_stddev = plan.add_attachment(
			context,
			{.name = "Shadow.FilteredSpatialStddev", .size = half_extent, .format = TEMP_FORMAT}
		);
		const auto history = plan.add_attachment(
			context,
			{.name = "Shadow.History", .size = half_extent, .format = VISIBILITY_FORMAT}
		);
		const auto upsample_bitmask = plan.add_attachment(
			context,
			{.name = "Shadow.UpsampleBitmask", .size = half_extent, .format = UPSAMPLE_BITMASK_FORMAT}
		);
		const auto full_shadow = plan.add_attachment(
			context,
			{.name = "Shadow.FullShadow", .size = full_extent, .format = VISIBILITY_FORMAT}
		);

		auto denoise =
			std::views::iota(0_u32, denoise_pass_count + 1)
			| std::views::transform([&plan, &context, half_extent](auto idx) {
				  return plan.add_attachment(
					  context,
					  {
						  .name = std::format("Shadow.Denoise.{}", idx),
						  .size = half_extent,
						  .format = DENOISE_FORMAT,
					  }
				  );
			  })
			| Error::collect();

		if (!init_sample) return init_sample.error().forward("Create init_sample failed");
		if (!spatial_mean) return spatial_mean.error().forward("Create spatial_mean failed");
		if (!spatial_stddev) return spatial_stddev.error().forward("Create spatial_stddev failed");
		if (!filtered_spatial_stddev)
			return filtered_spatial_stddev.error().forward("Create filtered_spatial_stddev failed");
		if (!history) return history.error().forward("Create history failed");
		if (!upsample_bitmask) return upsample_bitmask.error().forward("Create upsample_bitmask failed");
		if (!full_shadow) return full_shadow.error().forward("Create full shadow failed");
		if (!denoise) return denoise.error().forward("Create denoise failed");

		return ShadowResource{
			.full_extent = full_extent,
			.half_extent = half_extent,

			.init_sample = *init_sample,
			.spatial_mean = *spatial_mean,
			.spatial_stddev = *spatial_stddev,
			.filtered_spatial_stddev = *filtered_spatial_stddev,
			.history = *history,
			.denoise = std::move(*denoise),
			.upsample_bitmask = *upsample_bitmask,
			.full_shadow = *full_shadow,
		};
	}
}
