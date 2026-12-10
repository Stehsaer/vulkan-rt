///
/// @brief Final compositing
///
/// @details Takes HDR buffer, auto-exposure results and bloom (WIP) as input, composites and tonemaps to get
/// the final output.
/// @note The pass is designed to run inside a dynamic rendering session, the output is directly blended to
/// the framebuffer
///
export module render.pass.composite;

import common;
import glm;
import graphics;
import graphics.render_sched;
import render.pass.auto_exposure;
import render.pass.resource.luminance;
import std.compat;
import vulkan;

namespace render
{
	///
	/// @brief Composite pass
	///
	export struct CompositePass
	{
		glm::u32vec2 extent;
		graphics::RenderImageViewHandle luminance;

		///
		/// @brief Get the view usage for the dynamic rendering session
		///
		[[nodiscard]]
		std::vector<graphics::RenderImageViewUsage> get_pass_desc() const noexcept;

		///
		/// @param luminance Luminance resource (HDR image)
		///
		explicit CompositePass(const LuminanceResource& luminance) :
			extent(luminance.extent),
			luminance(luminance.attachment.view)
		{}
	};

	///
	/// @brief Composite pipeline
	///
	export class CompositePipeline
	{
	  public:

		///
		/// @brief Create a composite pipeline
		///
		/// @param target_format Format of the target image
		///
		[[nodiscard]]
		static std::expected<CompositePipeline, Error> create(
			const graphics::Context& context,
			vk::Format target_format
		) noexcept;

		///
		/// @brief Create a given number of bindings
		///
		[[nodiscard]]
		std::expected<std::vector<class CompositePipelineBinding>, Error> create_bindings(
			const graphics::Context& context,
			uint32_t count
		) const noexcept;

		///
		/// @brief Execute the composite pass
		///
		std::expected<void, Error> render(
			const vk::raii::CommandBuffer& command_buffer,
			const class CompositePipelineBinding& binding
		) const noexcept;

	  private:

		vk::raii::DescriptorSetLayout resource_layout;
		vk::raii::PipelineLayout pipeline_layout;
		vk::raii::Pipeline pipeline;
		vk::raii::Sampler input_sampler;

		explicit CompositePipeline(
			vk::raii::DescriptorSetLayout resource_layout,
			vk::raii::PipelineLayout pipeline_layout,
			vk::raii::Pipeline pipeline,
			vk::raii::Sampler input_sampler
		) :
			resource_layout(std::move(resource_layout)),
			pipeline_layout(std::move(pipeline_layout)),
			pipeline(std::move(pipeline)),
			input_sampler(std::move(input_sampler))
		{}

	  public:

		CompositePipeline(const CompositePipeline&) = delete;
		CompositePipeline(CompositePipeline&&) = default;
		CompositePipeline& operator=(const CompositePipeline&) = delete;
		CompositePipeline& operator=(CompositePipeline&&) = default;
	};

	///
	/// @brief Binding for composite pipeline
	///
	export class CompositePipelineBinding
	{
	  public:

		///
		/// @brief Bind data to the binding
		///
		/// @param exposure_result Exposure result from auto-exposure pass
		///
		void bind(
			const graphics::Context& context,
			const graphics::RenderRuntime& resource,
			const CompositePass& pass,
			graphics::ElementBufferRef<ExposureResult> exposure_result
		) noexcept;

	  private:

		std::shared_ptr<vk::raii::DescriptorPool> descriptor_pool;
		vk::raii::DescriptorSet descriptor_set;

		vk::Sampler sampler;

		std::optional<glm::u32vec2> extent = std::nullopt;

		[[nodiscard]]
		bool has_value() const noexcept
		{
			return extent.has_value();
		}

		explicit CompositePipelineBinding(
			std::shared_ptr<vk::raii::DescriptorPool> descriptor_pool,
			vk::raii::DescriptorSet descriptor_set,
			vk::Sampler sampler
		) :
			descriptor_pool(std::move(descriptor_pool)),
			descriptor_set(std::move(descriptor_set)),
			sampler(sampler)
		{}

		friend class CompositePipeline;

	  public:

		CompositePipelineBinding(const CompositePipelineBinding&) = delete;
		CompositePipelineBinding(CompositePipelineBinding&&) = default;
		CompositePipelineBinding& operator=(const CompositePipelineBinding&) = delete;
		CompositePipelineBinding& operator=(CompositePipelineBinding&& other) noexcept
		{
			// `descriptor_set` is allocated from `descriptor_pool`; destroy before moving
			if (this != &other)
			{
				this->~CompositePipelineBinding();
				std::construct_at(this, std::move(other));
			}
			return *this;
		}
	};
}
