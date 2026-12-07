module render.pass.resource.luminance;

namespace render
{
	std::expected<LuminanceResource, Error> LuminanceResource::create(
		const graphics::Context& context,
		graphics::RenderPlan& plan,
		glm::u32vec2 extent
	) noexcept
	{
		const auto luminance =
			plan.add_attachment(context, {.name = "Luminance", .size = extent, .format = FORMAT});
		if (!luminance) return luminance.error().forward("Create luminance image failed");

		return LuminanceResource{.extent = extent, .attachment = *luminance};
	}
}
