#include <libassert/assert.hpp>
#include <nlohmann/json.hpp>  // IWYU pragma: keep
#include <nlohmann/json_fwd.hpp>

import common;
import common.file;
import common.page;
import container.debug_trace;
import container.debug_value;
import main.argument;
import main.argument;
import main.graphics_context;
import main.page.load;
import std;
import util.span;

static Argument get_arguments(int argc, const char* argv[]) noexcept
{
	auto argument_parse_result = Argument::parse(std::span<const char*>(argv, argc));
	if (argument_parse_result) return std::move(*argument_parse_result);

	std::string model_path;

	std::print(std::cerr, "Manually input model path: ");
	std::getline(std::cin, model_path);

	return Argument{.model_path = std::move(model_path)};
}

static nlohmann::json summarize_error(const Error& e) noexcept
{
	using debug::operator""_key;

	const debug::Trace trace = {
		"errors"_key =
			e.chain() | std::views::transform([](const auto& err) { return debug::value::Error(err); }),
	};

	return trace.format<nlohmann::json>();
}

int main(int argc, const char* argv[]) noexcept
{
	const auto argument = get_arguments(argc, argv);

	try
	{
		auto context = std::make_shared<GraphicsContext>(
			GraphicsContext::create() | Error::unwrap("Create graphics context failed")
		);

		std::unique_ptr<Page> page =
			(page::LoadPage::from(context, argument) | Error::unwrap("Create load page failed")).as_ptr();

		while (page != nullptr) page = page->run() | Error::unwrap("Page run error");
	}
	catch (const Error& err)
	{
		for (const auto& e : err.chain())
		{
			std::println(std::cerr, "{}", e);
		}

		auto error_dump = summarize_error(err).dump();

		if (!file::write("error.json", util::as_bytes(error_dump)))
		{
			std::println("Dump error to file failed, writing to stdout.");
			std::println("{}", error_dump);
		}
		else
		{
			std::println("Error dumped to error.json");
		}
	}
}
