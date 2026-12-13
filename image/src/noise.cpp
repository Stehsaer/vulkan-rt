module image;

extern "C"
{
	extern const std::byte _binary_blue_noise_png_start;
	extern const std::byte _binary_blue_noise_png_end;

	extern const glm::u8vec2 _binary_stbn_bin_start;
	extern const glm::u8vec2 _binary_stbn_bin_end;

	extern const glm::u8vec2 _binary_uniform_disk_bin_start;
	extern const glm::u8vec2 _binary_uniform_disk_bin_end;
}

namespace image
{
	static std::span<const std::byte> blue_noise_data =
		{&_binary_blue_noise_png_start, &_binary_blue_noise_png_end};

	static std::unique_ptr<Image<Format::Unorm16, Layout::RGBA>> blue_noise_image = nullptr;
	static std::mutex blue_noise_mutex;

	std::expected<Image<Format::Unorm16, Layout::RGBA>, Error> get_blue_noise() noexcept
	{
		const std::scoped_lock lock(blue_noise_mutex);

		if (blue_noise_image) return *blue_noise_image;

		auto result = Image<Format::Unorm16, Layout::RGBA>::decode(blue_noise_data);
		if (!result) return result.error().forward("Decode embedded blue noise image failed");
		blue_noise_image = std::make_unique<Image<Format::Unorm16, Layout::RGBA>>(std::move(*result));

		return *blue_noise_image;
	}

	extern const std::span<const glm::u8vec2> stbn_noise{&_binary_stbn_bin_start, &_binary_stbn_bin_end};

	extern const std::span<const glm::u8vec2> uniform_disk{
		&_binary_uniform_disk_bin_start,
		&_binary_uniform_disk_bin_end,
	};
}
