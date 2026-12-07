export module common:formatter.vulkan;

import std;
import vulkan;

namespace vk_formatter
{
	template <typename T>
	concept FormattableType = requires(const T& value, std::string& out_str) {
		{ vk::to_string(value) } -> std::convertible_to<std::string>;
	};
}

// Formatter for vulkan structs
template <vk_formatter::FormattableType T>
struct std::formatter<T, char> : std::formatter<std::string, char>
{
	auto format(const T& value, std::format_context& ctx) const
	{
		return std::format_to(ctx.out(), "{}", vk::to_string(value));
	}
};

// Formatter for a range of vulkan structs
template <std::ranges::range Range>
	requires vk_formatter::FormattableType<std::ranges::range_value_t<Range>>
struct std::formatter<Range, char>
{
	constexpr auto parse(std::format_parse_context& ctx) { return ctx.begin(); }

	auto format(const Range& range, std::format_context& ctx) const
	{
		return std::format_to(
			ctx.out(),
			"[{}]",
			range
				| std::views::transform([](const auto& value) { return vk::to_string(value); })
				| std::views::join_with(std::string(", "))
				| std::ranges::to<std::string>()
		);
	}
};
