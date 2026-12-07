///
/// @brief Program argument
///
export module main.argument;

import common;
import std;

///
/// @brief Program argument
///
export struct Argument
{
	std::string model_path;

	///
	/// @brief Parse the argument
	///
	/// @param arguments Input argument
	/// @return Parsed argument or error
	///
	[[nodiscard]]
	static std::expected<Argument, Error> parse(std::span<const char*> arguments) noexcept;
};
