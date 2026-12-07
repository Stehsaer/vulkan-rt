module;

#include <coro/coro.hpp>

export module model.wavefront;

import common;
import container.async;
import container.tagged_type;
import model;
import std;

namespace model::obj
{
	///
	/// @brief State of the loading progress
	///
	///
	enum class ProgressState
	{
		Parsing,             // Parsing the obj file
		ProcessingMesh,      // Processing the mesh data
		ProcessingTextures,  // Processing the textures
	};

	using Progress = ::util::SyncedEnumVariant<
		::util::Tag<ProgressState::Parsing>,
		::util::Tag<ProgressState::ProcessingMesh, ::util::ProgressRef>,
		::util::Tag<ProgressState::ProcessingTextures>
	>;

	///
	/// @brief Load obj model from a file path
	/// @warning Due to the fact that obj file treats roughness and metalness textures separately,
	/// currently PBR material is not supported
	///
	/// @param thread_pool Thread pool to use for loading
	/// @param file_path File path
	/// @return Coroutine returning loaded model or error
	///
	[[nodiscard]]
	std::pair<coro::task<std::expected<Model, Error>>, std::shared_ptr<const Progress>> load_from_path(
		coro::thread_pool& thread_pool,
		const std::filesystem::path& file_path
	) noexcept;
}
