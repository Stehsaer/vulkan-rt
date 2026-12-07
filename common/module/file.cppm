export module common.file;

import common;
import std;
import std.compat;
import util.span;

export namespace file
{
	///
	/// @brief Read a file
	///
	/// @param size_limit Maximum size limit of the file, to prevent attacks. Defaults to 1GiB
	///
	[[nodiscard]]
	std::expected<std::vector<std::byte>, Error> read(
		const std::filesystem::path& path,
		size_t size_limit = 1024 * 1024 * 1024
	) noexcept;

	///
	/// @brief Mode of file writing
	///
	enum class WriteMode
	{
		Overwrite,
		Append,
	};

	///
	/// @brief Writes some data to the file
	///
	template <std::ranges::contiguous_range T>
	std::expected<void, Error> write(
		const std::filesystem::path& path,
		T&& data,
		WriteMode mode = WriteMode::Overwrite
	) noexcept
	{
		const auto byte_span = util::as_bytes(std::span(data));
		return write(path, byte_span, mode);
	}

	///
	/// @brief Writes some bytes to the file
	///
	[[nodiscard]]
	std::expected<void, Error> write(
		const std::filesystem::path& path,
		std::span<const std::byte> data,
		WriteMode mode = WriteMode::Overwrite
	) noexcept;
}
