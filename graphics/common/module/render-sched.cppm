///
/// @brief Render scheduler utility
/// @details
/// Provide auto barrier insertion and manages images and passes.
///
/// ### Naming notation
///
/// - `Handle`: integer handle, represents an ID, not an actual resources. Resources are created at runtime.
/// - `Description`: user-provided descriptions
/// - `Metadata`: metadata compiled from descriptions
///
/// ### Usage
///
/// - Register images, image views, external images and passes at `RenderPlan`
/// - Compile the `RenderPlan` into `RenderSchedule`
/// - Instantiate a `RenderRuntime` from `RenderSchedule` by providing frame count
/// - Run the runtime inside a command buffer
///
/// ### Rules and concepts
///
/// - There are two types of images and image views: external and internal
/// - Internal images can be created given descriptions, and multiple image views can reference one internal
/// image. They are managed and created by the runtime.
/// - External images and image views comes in pairs. It's not allowed to create an image view that references
/// an external image. They are linked to the runtime before rendering
/// - Passes declare usages for one or more images and barriers are inserted automatically. There isn't any
/// automatic scheduling of passes. The passes need to be executed at the exact order they are registered in
/// the plan.
///
/// @warning The relationships / dependencies / references between different entities are messy like sh*t.
/// Read carefully.
///
export module graphics.render_sched;

import common;
import container.cycle;
import container.tagged_type;
import glm;
import graphics;
import std.compat;
import vulkan;

namespace graphics::sched_detail
{
	enum class HandleType
	{
		Image,
		View,
		Pass,
		ImageSlot,
		ViewSlot,
	};

	template <HandleType>
	class Handle
	{
	  public:

		[[nodiscard]]
		constexpr uint32_t id() const noexcept
		{
			return index;
		}

		constexpr auto operator<=>(const Handle& other) const noexcept = default;

		constexpr Handle(uint32_t id) :
			index(id)
		{}

	  private:

		uint32_t index;

	  public:

		Handle(const Handle&) = default;
		Handle(Handle&&) = default;
		Handle& operator=(const Handle&) = default;
		Handle& operator=(Handle&&) = default;
	};
}

namespace graphics
{
	///
	/// @brief Describes a general image memory access
	///
	export struct RenderImageAccess
	{
		///
		/// @brief Undefined image access
		///
		static const RenderImageAccess undefined;

		vk::PipelineStageFlags2 stage;
		vk::AccessFlags2 access;
		vk::ImageLayout layout;

		constexpr auto operator<=>(const RenderImageAccess&) const noexcept = default;

		///
		/// @brief Query if the access reads or writes
		///
		[[nodiscard]]
		std::pair<bool, bool> rw() const noexcept;
	};

	///
	/// @brief Describes the usage of an image in frame context
	///
	export struct RenderImageUsage
	{
		vk::PipelineStageFlags2 stage;
		vk::AccessFlags2 access;
		vk::ImageLayout layout;
		vk::ImageUsageFlags usage;

		bool prev_frame = false;

		constexpr operator RenderImageAccess() const noexcept
		{
			return {.stage = stage, .access = access, .layout = layout};
		}

		///
		/// @brief Query if the usage reads or writes
		///
		[[nodiscard]]
		std::pair<bool, bool> rw() const noexcept;
	};

	///
	/// @brief Handle for a logical render pass
	///
	export using RenderPassHandle = sched_detail::Handle<sched_detail::HandleType::Pass>;

	///
	/// @brief Handle for an image. The runtime automatically maps the image handle to an actual resource
	///
	export using RenderImageHandle = sched_detail::Handle<sched_detail::HandleType::Image>;

	///
	/// @brief Handle for an image view
	///
	export struct RenderImageViewHandle : public sched_detail::Handle<sched_detail::HandleType::View>
	{
		using Handle<sched_detail::HandleType::View>::operator=;
		using Handle<sched_detail::HandleType::View>::Handle;

		constexpr auto operator<=>(const RenderImageViewHandle& other) const noexcept = default;

		///
		/// @brief Forms an image usage assiciated with this image view handle
		///
		[[nodiscard]]
		constexpr struct RenderImageViewUsage use(struct RenderImageUsage usage) const noexcept;
	};

	///
	/// @brief Aggregate handle that holds a pair of linked image and image view handle
	///
	export struct RenderAttachmentHandle
	{
		RenderImageHandle image;
		RenderImageViewHandle view;

		///
		/// @brief Forms an image usage assiciated with this attachment handle
		///
		[[nodiscard]]
		constexpr struct RenderImageViewUsage use(struct RenderImageUsage usage) const noexcept;

		operator RenderImageHandle() const noexcept { return image; }
		operator RenderImageViewHandle() const noexcept { return view; }
	};

	///
	/// @brief Description of an internal image (managed by the runtime)
	///
	export struct RenderImageDescription
	{
		std::string name = "Unnamed-Image";
		glm::u32vec2 size;
		vk::Format format;
		uint32_t mip_count = 1;
	};

	///
	/// @brief Describes an external image (linked externally from runtime)
	///
	export struct RenderExternalImageDescription
	{
		std::string name = "Unnamed-External-Image";

		vk::Format format;

		/// @brief Usage before runtime starts
		RenderImageAccess pre;

		/// @brief Usage after runtime ends
		RenderImageAccess post;
	};

	///
	/// @brief Description of an image view (internal image only)
	///
	export struct RenderImageViewDescription
	{
		RenderImageHandle image;
		uint32_t base_level = 0;
		uint32_t level_count = 1;

		constexpr auto operator<=>(const RenderImageViewDescription& other) const noexcept = default;
	};

	///
	/// @brief Usage of an image view. Will be resolved into `RenderImageLevelUsage`
	///
	export struct RenderImageViewUsage
	{
		RenderImageViewHandle view;
		RenderImageUsage usage;
	};

	///
	/// @brief Usage of a specific level of an image
	///
	export struct RenderImageLevelUsage
	{
		RenderImageHandle image;
		uint32_t level;
		RenderImageUsage usage;
	};

	///
	/// @brief Describes a render pass
	///
	export struct RenderPassDescription
	{
		std::string name = "Unnamed-Pass";

		/// @brief List of used images
		std::vector<RenderImageViewUsage> usages;
	};

	///
	/// @brief Resolved description of a render pass
	///
	struct RenderPassDescriptionResolved
	{
		std::string name;
		std::vector<RenderImageLevelUsage> usages;
	};

	///
	/// @brief Metadata for an image slot
	///
	export class RenderImageSlotMetadata
	{
	  public:

		struct Internal
		{
			/// @brief Images that are mapped to this slot
			std::flat_set<RenderImageHandle> mapped_image;

			vk::Format format;

			/// @brief Image usage, excluding `TransferDst`. `TransferDst` is determined by `require_clear`
			vk::ImageUsageFlags usage;

			glm::u32vec2 extent;
			uint32_t levels;

			bool require_clear;
		};

		struct External
		{
			/// @brief External image handle that is mapped to this slot
			RenderImageHandle image_handle;

			/// @brief External image view handle that is mapped to the image `image_handle`
			RenderImageViewHandle view_handle;

			/// @brief Access before the runtime
			RenderImageAccess pre_access;

			/// @brief Access after the runtime
			RenderImageAccess post_access;
		};

		RenderImageSlotMetadata(Internal data) :
			data(std::move(data))
		{}

		RenderImageSlotMetadata(External data) :
			data(data)
		{}

		///
		/// @brief Checks if the slot is external
		///
		[[nodiscard]]
		bool is_external() const noexcept
		{
			return std::holds_alternative<External>(data);
		}

		///
		/// @brief Gets the internal info
		///
		[[nodiscard]]
		const Internal& internal() const noexcept
		{
			return std::get<Internal>(data);
		}

		///
		/// @brief Gets the external info
		///
		[[nodiscard]]
		const External& external() const noexcept
		{
			return std::get<External>(data);
		}

	  private:

		std::variant<Internal, External> data;

	  public:

		RenderImageSlotMetadata(const RenderImageSlotMetadata&) = default;
		RenderImageSlotMetadata(RenderImageSlotMetadata&&) = default;
		RenderImageSlotMetadata& operator=(const RenderImageSlotMetadata&) = default;
		RenderImageSlotMetadata& operator=(RenderImageSlotMetadata&&) = default;
	};

	///
	/// @brief Metadata for an image handle
	///
	export struct RenderImageMetadata
	{
		std::string name;

		/// @brief ID of the mapped slot
		uint32_t slot;
	};

	///
	/// @brief Metadata for an image view slot
	///
	export class RenderImageViewSlotMetadata
	{
	  public:

		using Internal = RenderImageViewDescription;
		using External = RenderImageHandle;

		RenderImageViewSlotMetadata(std::variant<Internal, External> data) :
			data(data)
		{}

		///
		/// @brief Checks if the slot is external
		///
		[[nodiscard]]
		bool is_external() const noexcept
		{
			return std::holds_alternative<External>(data);
		}

		///
		/// @brief Gets the internal info
		///
		[[nodiscard]]
		const Internal& internal() const noexcept
		{
			return std::get<Internal>(data);
		}

		///
		/// @brief Gets the external info
		///
		[[nodiscard]]
		const External& external() const noexcept
		{
			return std::get<External>(data);
		}

	  private:

		std::variant<Internal, External> data;

	  public:

		RenderImageViewSlotMetadata(const RenderImageViewSlotMetadata&) = default;
		RenderImageViewSlotMetadata(RenderImageViewSlotMetadata&&) = default;
		RenderImageViewSlotMetadata& operator=(const RenderImageViewSlotMetadata&) = default;
		RenderImageViewSlotMetadata& operator=(RenderImageViewSlotMetadata&&) = default;
	};

	///
	/// @brief Metadata describing an image view handle
	///
	export struct RenderImageViewMetadata
	{
		/// @brief ID of the mapped slot
		uint32_t slot;
	};

	///
	/// @brief Metadata for a render pass
	///
	export struct RenderPassMetadata
	{
		///
		/// @brief A barrier linked to a slot
		///
		struct Barrier
		{
			RenderImageAccess access;
			vk::ImageAspectFlags aspects;
			uint32_t slot_index;
			uint32_t level;
			bool prev_frame;
		};

		std::string name;

		/// @brief List of resolved used images, inferred from the original description
		std::vector<RenderImageLevelUsage> image_usages;

		/// @brief Barriers to execute before the pass.
		/// @details May contain images from other pass (as a result of read merging)
		std::vector<Barrier> barriers;
	};

	///
	/// @brief A compiled render schedule from the render pass. Call `RenderRuntime::create` to create a
	/// runtime from it
	///
	export struct RenderSchedule
	{
		std::vector<RenderImageSlotMetadata> image_slots;
		std::vector<RenderImageMetadata> images;
		std::vector<RenderImageViewSlotMetadata> view_slots;
		std::vector<RenderImageViewMetadata> views;
		std::vector<RenderPassMetadata> passes;
		std::vector<RenderPassMetadata::Barrier> final_barriers;
	};

	///
	/// @brief Plan of render. Invoke `add_xxx` functions to add images, views or passes
	///
	export class RenderPlan
	{
	  public:

		using ImageMetadata = std::variant<
			RenderImageDescription /* Internal */,
			std::pair<RenderExternalImageDescription, RenderImageViewHandle> /* External: (desc, view) */
		>;

		using ViewSlotMetadata =
			std::variant<RenderImageViewDescription /* Internal */, RenderImageHandle /* External */>;

		RenderPlan() = default;

		///
		/// @brief Add an image to the plan
		///
		[[nodiscard]]
		std::expected<RenderImageHandle, Error> add_image(
			const Context& context,
			const RenderImageDescription& desc
		) noexcept;

		///
		/// @brief Add an image view to the plan. Viewing an external image is not allowed
		///
		[[nodiscard]]
		std::expected<RenderImageViewHandle, Error> add_view(
			const Context& context,
			const RenderImageViewDescription& desc
		) noexcept;

		///
		/// @brief Add an image view referring to all levels in the given image
		///
		[[nodiscard]]
		std::expected<RenderImageViewHandle, Error> add_view(
			const Context& context,
			RenderImageHandle image
		) noexcept;

		///
		/// @brief Add an external attachment. Not managed by the runtime.
		///
		[[nodiscard]]
		std::expected<RenderAttachmentHandle, Error> add_ext_attachment(
			const Context& context,
			const RenderExternalImageDescription& desc
		) noexcept;

		///
		/// @brief Add an internal attachment, where the view refers to all levels in the image
		///
		[[nodiscard]]
		std::expected<RenderAttachmentHandle, Error> add_attachment(
			const Context& context,
			const RenderImageDescription& desc
		) noexcept;

		///
		/// @brief Add a render pass
		/// @warning Remember that the passes must be executed at the exact order they are added through this
		/// function
		///
		[[nodiscard]]
		std::expected<RenderPassHandle, Error> add_pass(
			const Context& context,
			const RenderPassDescription& desc
		) noexcept;

		///
		/// @brief Compile the plan into a schedule
		///
		[[nodiscard]]
		std::expected<RenderSchedule, Error> compile(const Context& context) const noexcept;

	  private:

		std::vector<ImageMetadata> images;
		std::vector<ViewSlotMetadata> views;

		// Mapped view slot ID of views
		std::vector<uint32_t> view_map;

		// Quick lookup from view desc. to view slot
		std::map<RenderImageViewDescription, uint32_t> view_lookup;

		std::vector<RenderPassDescriptionResolved> passes;

	  public:

		RenderPlan(const RenderPlan&) = delete;
		RenderPlan(RenderPlan&&) = default;
		RenderPlan& operator=(const RenderPlan&) = delete;
		RenderPlan& operator=(RenderPlan&&) = default;
	};

	///
	/// @brief Previous-frame tag. Used to reference prev-frame resource
	///
	export constexpr struct RenderPrevFrameTag
	{
	} prev_frame = {};

	///
	/// @brief Render runtime. Manages internal resources
	///
	export class RenderRuntime
	{
	  public:

		///
		/// @brief Create a render runtime
		///
		/// @param frame_count Number of frames to hold in the runtime. Must be >= 2
		///
		[[nodiscard]]
		static std::expected<RenderRuntime, Error> create(
			const Context& context,
			const RenderSchedule& schedule,
			uint32_t frame_count
		) noexcept;

		///
		/// @brief Link external images and image view. Must be called before `begin_render`
		///
		/// @param id ID of the external image. The view ID will be inferred from the image ID
		/// @param attachment External attachment
		///
		[[nodiscard]]
		std::expected<void, Error> link_external(
			RenderImageHandle id,
			const AttachmentView& attachment
		) noexcept;

		///
		/// @brief Starts rendering. Make sure all external images are linked
		///
		/// @param enable_query Enable performance measurement in the current frame
		///
		[[nodiscard]]
		std::expected<void, Error> begin_render(
			const vk::raii::CommandBuffer& command_buffer,
			bool enable_query
		) noexcept;

		///
		/// @brief Begin a render pass
		/// @note There's no `end_pass`. The current pass will be ended when next pass starts
		/// @warning Passes must begin at the exact order they are registered at the plan
		///
		[[nodiscard]]
		std::expected<void, Error> begin_pass(
			const vk::raii::CommandBuffer& command_buffer,
			RenderPassHandle pass_handle
		) noexcept;

		///
		/// @brief Finalize the rendering
		///
		[[nodiscard]]
		std::expected<void, Error> finalize_render(const vk::raii::CommandBuffer& command_buffer) noexcept;

		///
		/// @brief Cycle the render runtime and reset states for the next frame. Call it after
		/// `finalize_render`
		///
		[[nodiscard]]
		std::expected<void, Error> cycle() noexcept;

		///
		/// @brief Gets an image by ID from the current frame.
		/// @return The image handle. `nullptr` if the image is external and isn't linked yet
		///
		[[nodiscard]]
		vk::Image operator[](RenderImageHandle id) const noexcept;

		///
		/// @brief Gets an image view by ID from the current frame
		/// @return The image view handle. `nullptr` if the image view is external and isn't linked yet
		///
		[[nodiscard]]
		vk::ImageView operator[](RenderImageViewHandle id) const noexcept;

		///
		/// @brief Gets an image by ID from the previous frame
		/// @return The image handle. `nullptr` if the image is external
		///
		[[nodiscard]]
		vk::Image operator[](RenderPrevFrameTag, RenderImageHandle id) const noexcept;

		///
		/// @brief Gets an image view by ID from the previous frame
		/// @return The image view handle. `nullptr` if the image view is external
		///
		[[nodiscard]]
		vk::ImageView operator[](RenderPrevFrameTag, RenderImageViewHandle id) const noexcept;

		///
		/// @brief Number of frames in the runtime
		///
		[[nodiscard]]
		size_t frame_count() const noexcept
		{
			return frames.size();
		}

		///
		/// @brief Get the render schedule metadata as reference
		///
		[[nodiscard]]
		const RenderSchedule& get_schedule() const noexcept
		{
			return schedule;
		}

		///
		/// @brief Get the time of passes in GPU timestamp precision. Query needs to be turned on at
		/// `begin_render`. Must be called before `begin_render`
		///
		/// @note The result comes from several frames before the current frame, minimize waiting
		///
		/// @retval std::vector<uint64_t> Time-units elapsed for each pass
		/// @retval std::nullopt Timestamp not available
		/// @retval Error Something went wrong with Vulkan, or incorrect call site
		///
		[[nodiscard]]
		std::expected<std::optional<std::pmr::vector<uint64_t>>, Error> query_time(
			std::pmr::memory_resource& memory_resource = *std::pmr::new_delete_resource()
		) const noexcept;

	  private:

		enum class State
		{
			Idle,
			Rendering,
			Done,
		};

		struct Frame
		{
			using ImageSlots = std::vector<std::variant<vk::Image, graphics::Image>>;

			// (slot_index, level) -> prev_state
			using ImageSlotState = std::flat_map<std::pair<uint32_t, uint32_t>, RenderImageAccess>;

			using ViewSlots = std::vector<std::variant<vk::ImageView, vk::raii::ImageView>>;

			ImageSlots slots;
			ImageSlotState slot_states;
			ViewSlots view_slots;

			bool has_query = false;
			vk::raii::QueryPool query_pool;
		};

		friend struct FrameCreateImpl;

		util::Cycle<Frame> frames;
		RenderSchedule schedule;
		std::vector<vk::ImageMemoryBarrier2> cache;
		bool enable_debug_marker;

		using StateRecord = util::EnumVariant<
			util::Tag<State::Idle>,
			util::Tag<State::Rendering, uint32_t>,
			util::Tag<State::Done>
		>;

		StateRecord state = StateRecord::from<State::Idle>();

		void run_barriers(const vk::raii::CommandBuffer& command_buffer, uint32_t idx) noexcept;

		explicit RenderRuntime(util::Cycle<Frame> frames, RenderSchedule schedule, bool enable_debug_marker) :
			frames(std::move(frames)),
			schedule(std::move(schedule)),
			enable_debug_marker(enable_debug_marker)
		{}

	  public:

		RenderRuntime(const RenderRuntime&) = delete;
		RenderRuntime(RenderRuntime&&) = default;
		RenderRuntime& operator=(const RenderRuntime&) = delete;
		RenderRuntime& operator=(RenderRuntime&&) = default;
	};

	const RenderImageAccess RenderImageAccess::undefined = {
		.stage = {},
		.access = {},
		.layout = vk::ImageLayout::eUndefined,
	};

	constexpr RenderImageViewUsage RenderImageViewHandle::use(RenderImageUsage usage) const noexcept
	{
		return {.view = *this, .usage = usage};
	}

	constexpr RenderImageViewUsage RenderAttachmentHandle::use(struct RenderImageUsage usage) const noexcept
	{
		return view.use(usage);
	}
}
