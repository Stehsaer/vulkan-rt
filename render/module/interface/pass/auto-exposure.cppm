///
/// @brief Auto exposure on HDR image
///
/// @details
/// The pipeline uses binned histogram algorithm. It's tweaked to weight more on bright areas and
/// preserve more details in those areas. Additional parameters and weight mask can be provided.
///
/// The algorithm is split into 3 stages:
///
/// 1. Clear: clear histogram buffer
/// 2. Binning: quickly bin every pixel into histogram
/// 3. Reduce: compute the proper multiplier based on the histogram
///
export module render.pass.auto_exposure;

import common;
import glm;
import graphics;
import graphics.render_sched;
import render.pass.resource.luminance;
import std.compat;
import vulkan;

namespace render
{
	///
	/// @brief Exposure parameters
	///
	export struct ExposureParam
	{
		float min_log_luminance;  // Lower bound of the smallest bin
		float max_log_luminance;  // Upper bound of the largest bin
		float delta_time;         // Delta-time of the current frame
		float exposure_mult;      // Multiplier for the exposure value
		float adaptation_rate;    // Rate at which the exposure adapts to changes in scene brightness
		glm::u32vec2 image_size;  // Size of the input image for which the histogram was computed
	};

	///
	/// @brief Exposure result of current frame. Used for final compositing or bloom
	///
	export struct ExposureResult
	{
		float luminance_mult;  // Multiplier for the luminance values
	};

	///
	/// @brief Cross-frame exposure data
	///
	struct ExposureFrame
	{
		float mid_luminance;
	};

	///
	/// @brief 32-bit counter for histograms
	///
	using ExposureHistogramType = uint32_t;

	///
	/// @brief 256 histogram bins. Enough for proper exposure calculation
	///
	constexpr uint32_t EXPOSURE_HISTOGRAM_BIN_COUNT = 256;

	///
	/// @brief Auto exposure pass
	///
	export struct AutoExposurePass
	{
		graphics::RenderPassHandle id;

		glm::u32vec2 extent;
		graphics::RenderImageViewHandle luminance;

		static std::expected<AutoExposurePass, Error> create(
			const graphics::Context& context,
			graphics::RenderPlan& plan,
			const LuminanceResource& luminance
		) noexcept;
	};

	export class AutoExposureResource
	{
	  public:

		///
		/// @brief Create the auto-exposure resources
		///
		/// @param device Graphics context
		/// @return Created auto-exposure resource or error
		///
		[[nodiscard]]
		static std::expected<AutoExposureResource, Error> create(const graphics::Context& device) noexcept;

		struct View
		{
			// Histogram buffer with `EXPOSURE_HISTOGRAM_BIN_COUNT` bins
			graphics::ElementBufferRef<ExposureHistogramType[EXPOSURE_HISTOGRAM_BIN_COUNT]> histogram_buffer;

			// Exposure result buffer, contains the exposure result of the current frame
			graphics::ElementBufferRef<ExposureResult> exposure_result_buffer;

			// Exposure frame buffer, contains the internal exposure frame data of the current frame
			graphics::ElementBufferRef<ExposureFrame> exposure_frame_buffer;

			const View* operator->() const noexcept { return this; }
		};

		View operator->() const noexcept
		{
			return {
				.histogram_buffer = histogram_buffer,
				.exposure_result_buffer = exposure_result_buffer,
				.exposure_frame_buffer = exposure_frame_buffer,
			};
		}

	  private:

		graphics::ElementBuffer<ExposureHistogramType[EXPOSURE_HISTOGRAM_BIN_COUNT]> histogram_buffer;
		graphics::ElementBuffer<ExposureResult> exposure_result_buffer;
		graphics::ElementBuffer<ExposureFrame> exposure_frame_buffer;

		explicit AutoExposureResource(
			graphics::ElementBuffer<ExposureHistogramType[EXPOSURE_HISTOGRAM_BIN_COUNT]> histogram_buffer,
			graphics::ElementBuffer<ExposureResult> exposure_result_buffer,
			graphics::ElementBuffer<ExposureFrame> exposure_frame_buffer
		) :
			histogram_buffer(std::move(histogram_buffer)),
			exposure_result_buffer(std::move(exposure_result_buffer)),
			exposure_frame_buffer(std::move(exposure_frame_buffer))
		{}

	  public:

		AutoExposureResource(const AutoExposureResource&) = delete;
		AutoExposureResource(AutoExposureResource&&) = default;
		AutoExposureResource& operator=(const AutoExposureResource&) = delete;
		AutoExposureResource& operator=(AutoExposureResource&&) = default;
	};

	///
	/// @brief Pipeline for auto-exposure
	///
	export class AutoExposurePipeline
	{
	  public:

		///
		/// @brief Create a auto-exposure pipeline
		///
		[[nodiscard]]
		static std::expected<AutoExposurePipeline, Error> create(const graphics::Context& context) noexcept;

		///
		/// @brief Create bindings
		///
		[[nodiscard]]
		std::expected<std::vector<class AutoExposurePipelineBinding>, Error> create_bindings(
			const graphics::Context& context,
			uint32_t count
		) const noexcept;

		///
		/// @brief Computes auto-exposure
		///
		std::expected<void, Error> compute(
			const vk::raii::CommandBuffer& command_buffer,
			graphics::RenderRuntime& runtime,
			const class AutoExposurePipelineBinding& binding
		) const noexcept;

	  private:

		vk::raii::DescriptorSetLayout clear_resource_layout, histogram_resource_layout,
			reduce_resource_layout;
		vk::raii::PipelineLayout clear_pipeline_layout, histogram_pipeline_layout, reduce_pipeline_layout;
		vk::raii::Pipeline clear_pipeline, histogram_pipeline, reduce_pipeline;

		vk::raii::Sampler input_sampler;
		vk::raii::Sampler mask_sampler;

		friend class AutoExposurePipelineBinding;

		explicit AutoExposurePipeline(
			vk::raii::DescriptorSetLayout clear_resource_layout,
			vk::raii::DescriptorSetLayout histogram_resource_layout,
			vk::raii::DescriptorSetLayout reduce_resource_layout,
			vk::raii::PipelineLayout clear_pipeline_layout,
			vk::raii::PipelineLayout histogram_pipeline_layout,
			vk::raii::PipelineLayout reduce_pipeline_layout,
			vk::raii::Pipeline clear_pipeline,
			vk::raii::Pipeline histogram_pipeline,
			vk::raii::Pipeline reduce_pipeline,
			vk::raii::Sampler input_sampler,
			vk::raii::Sampler mask_sampler
		) :
			clear_resource_layout(std::move(clear_resource_layout)),
			histogram_resource_layout(std::move(histogram_resource_layout)),
			reduce_resource_layout(std::move(reduce_resource_layout)),
			clear_pipeline_layout(std::move(clear_pipeline_layout)),
			histogram_pipeline_layout(std::move(histogram_pipeline_layout)),
			reduce_pipeline_layout(std::move(reduce_pipeline_layout)),
			clear_pipeline(std::move(clear_pipeline)),
			histogram_pipeline(std::move(histogram_pipeline)),
			reduce_pipeline(std::move(reduce_pipeline)),
			input_sampler(std::move(input_sampler)),
			mask_sampler(std::move(mask_sampler))
		{}

	  public:

		AutoExposurePipeline(const AutoExposurePipeline&) = delete;
		AutoExposurePipeline(AutoExposurePipeline&&) = default;
		AutoExposurePipeline& operator=(const AutoExposurePipeline&) = delete;
		AutoExposurePipeline& operator=(AutoExposurePipeline&&) = default;
	};

	///
	/// @brief Binding for auto-exposure pipeline
	///
	export class AutoExposurePipelineBinding
	{
	  public:

		///
		/// @brief Bind resources to the binding
		///
		/// @param pass_resource Pass resource of the **current** frame
		/// @param prev_pass_resource Pass resource of the **previous** frame
		/// @param exposure_param Additional parameters for exposure
		/// @param mask_image_view Image view, used to designate weights for different areas
		///
		void bind(
			const graphics::Context& context,
			const graphics::RenderRuntime& runtime,
			const AutoExposureResource& pass_resource,
			const AutoExposureResource& prev_pass_resource,
			const AutoExposurePass& pass,
			graphics::ElementBufferRef<ExposureParam> exposure_param,
			vk::ImageView mask_image_view
		) noexcept;

	  private:

		std::shared_ptr<vk::raii::DescriptorPool> descriptor_pool;
		vk::raii::DescriptorSet clear_descriptor_set, histogram_descriptor_set, reduce_descriptor_set;

		vk::Sampler input_sampler;
		vk::Sampler mask_sampler;

		struct Resource
		{
			glm::u32vec2 extent;
			graphics::RenderPassHandle pass_id;
		};

		std::optional<Resource> resource;

		const Resource* operator->() const noexcept { return resource.operator->(); }

		[[nodiscard]]
		bool has_value() const noexcept
		{
			return resource.has_value();
		}

		explicit AutoExposurePipelineBinding(
			std::shared_ptr<vk::raii::DescriptorPool> descriptor_pool,
			vk::raii::DescriptorSet clear_descriptor_set,
			vk::raii::DescriptorSet histogram_descriptor_set,
			vk::raii::DescriptorSet reduce_descriptor_set,
			vk::Sampler input_sampler,
			vk::Sampler mask_sampler
		) :
			descriptor_pool(std::move(descriptor_pool)),
			clear_descriptor_set(std::move(clear_descriptor_set)),
			histogram_descriptor_set(std::move(histogram_descriptor_set)),
			reduce_descriptor_set(std::move(reduce_descriptor_set)),
			input_sampler(input_sampler),
			mask_sampler(mask_sampler)
		{}

		friend class AutoExposurePipeline;

	  public:

		AutoExposurePipelineBinding(const AutoExposurePipelineBinding&) = delete;
		AutoExposurePipelineBinding(AutoExposurePipelineBinding&&) = default;
		AutoExposurePipelineBinding& operator=(const AutoExposurePipelineBinding&) = delete;
		AutoExposurePipelineBinding& operator=(AutoExposurePipelineBinding&& other) noexcept
		{
			// Descriptor sets are allocated from `descriptor_pool`; destroy before moving
			if (this != &other)
			{
				this->~AutoExposurePipelineBinding();
				std::construct_at(this, std::move(other));
			}
			return *this;
		}
	};
}
