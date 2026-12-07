///
/// @brief Ray-traced shadow pass
/// @details
/// Generates initial samples with monte-carlo method, then properly denoise temporally and spatially.
///
/// Passes include:
/// 1. `TracePass`: run hardware raytrace and gets the initial result
/// 2. `SpatialVariancePass`: calculate spatial mean & stddev for clamping
/// 3. `TemporalDenoisePass`: denoises by temporal accumulation and applies clamping
/// 4. `SpatialDenoisePass`: runs SVGF-style denoising
/// 5. `UpsamplePass`: upsamples half-res results to full-res
///
export module render.pass.shadow;

export import :resource;
export import :spatial_denoise;
export import :spatial_variance;
export import :temporal_denoise;
export import :trace;
export import :upsample;

export namespace render
{
	///
	/// @brief Raytrace shadow pass
	///
	class ShadowPass
	{
	  public:

		///
		/// @brief Create a shadow pass
		///
		/// @param denoise_pass_count Count of total denoise passes.
		///
		/// @warning Denoise pass count has to match (or less than) that number in `ShadowPipelineBinding`
		///
		[[nodiscard]]
		static std::expected<ShadowPass, Error> create(
			const graphics::Context& context,
			graphics::RenderPlan& plan,
			const HalfGbufferResource& half_gbuffer,
			const GbufferResource& gbuffer,
			const MotionVectorResource& motion_vector,
			glm::u32vec2 extent,
			uint32_t denoise_pass_count
		) noexcept;

		///
		/// @brief Run the shadow pass
		///
		[[nodiscard]]
		std::expected<void, Error> run(
			const vk::raii::CommandBuffer& command_buffer,
			graphics::RenderRuntime& runtime,
			const class ShadowPipeline& pipeline,
			const class ShadowPipelineBinding& binding
		) const noexcept;

		///
		/// @brief Get handle of the final output
		///
		[[nodiscard]]
		graphics::RenderImageViewHandle get_output() const noexcept
		{
			return resource.full_shadow;
		}

	  private:

		ShadowResource resource;

		shadow::TracePass trace;
		shadow::SpatialVariancePass spatial_variance;
		shadow::TemporalDenoisePass temporal_denoise;
		shadow::SpatialDenoisePass spatial_denoise;
		shadow::UpsamplePass upsample;

		friend class ShadowPipelineBinding;

		explicit ShadowPass(
			ShadowResource resource,
			const shadow::TracePass& trace,
			const shadow::SpatialVariancePass& spatial_variance,
			const shadow::TemporalDenoisePass& temporal_denoise,
			shadow::SpatialDenoisePass spatial_denoise,
			const shadow::UpsamplePass& upsample
		) :
			resource(std::move(resource)),
			trace(trace),
			spatial_variance(spatial_variance),
			temporal_denoise(temporal_denoise),
			spatial_denoise(std::move(spatial_denoise)),
			upsample(upsample)
		{}

	  public:

		ShadowPass(const ShadowPass&) = delete;
		ShadowPass(ShadowPass&&) = default;
		ShadowPass& operator=(const ShadowPass&) = delete;
		ShadowPass& operator=(ShadowPass&&) = default;
	};

	///
	/// @brief Pipeline of the shadow
	///
	class ShadowPipeline
	{
	  public:

		///
		/// @brief Create the shadow pipeline
		///
		[[nodiscard]]
		static std::expected<ShadowPipeline, Error> create(
			const graphics::Context& context,
			const MaterialLayout& material_layout,
			const RaytraceResourceLayout& raytrace_layout
		) noexcept;

		///
		/// @brief Create given amount of binding objects
		///
		/// @param denoise_pass_count Count of denoise passes. It can't be smaller than that number in
		/// `ShadowPass`, or the pass will fail
		///
		[[nodiscard]]
		std::expected<std::vector<class ShadowPipelineBinding>, Error> create_bindings(
			const graphics::Context& context,
			uint32_t count,
			uint32_t denoise_pass_count
		) const noexcept;

	  private:

		shadow::TracePipeline trace;
		shadow::SpatialVariancePipeline spatial_variance;
		shadow::TemporalDenoisePipeline temporal_denoise;
		shadow::SpatialDenoisePipeline spatial_denoise;
		shadow::UpsamplePipeline upsample;

		friend ShadowPass;

		explicit ShadowPipeline(
			shadow::TracePipeline trace,
			shadow::SpatialVariancePipeline spatial_variance,
			shadow::TemporalDenoisePipeline temporal_denoise,
			shadow::SpatialDenoisePipeline spatial_denoise,
			shadow::UpsamplePipeline upsample
		) :
			trace(std::move(trace)),
			spatial_variance(std::move(spatial_variance)),
			temporal_denoise(std::move(temporal_denoise)),
			spatial_denoise(std::move(spatial_denoise)),
			upsample(std::move(upsample))
		{}

	  public:

		ShadowPipeline(const ShadowPipeline&) = delete;
		ShadowPipeline(ShadowPipeline&&) = default;
		ShadowPipeline& operator=(const ShadowPipeline&) = delete;
		ShadowPipeline& operator=(ShadowPipeline&&) = default;
	};

	///
	/// @brief Binding for shadow pipeline
	///
	class ShadowPipelineBinding
	{
	  public:

		///
		/// @brief Bind resources to the binding
		///
		/// @param noise_tex Dual-channel 3D noise texture, required to be 128x128x64 in size
		/// @param frame_index Frame index, increments in each frame ideally
		///
		void bind(
			const graphics::Context& context,
			const graphics::RenderRuntime& runtime,
			const ShadowPass& pass,
			const MaterialList& material_list,
			const Tlas& tlas,
			const RaytraceResource& raytrace_resource,
			graphics::ElementBufferRef<Camera> camera,
			graphics::ElementBufferRef<DirectLight> direct_light,
			vk::ImageView noise_tex,
			uint32_t frame_index
		) noexcept;

	  private:

		shadow::TracePipelineBinding trace;
		shadow::SpatialVariancePipelineBinding spatial_variance;
		shadow::TemporalDenoisePipelineBinding temporal_denoise;
		shadow::SpatialDenoisePipelineBinding spatial_denoise;
		shadow::UpsamplePipelineBinding upsample;

		friend ShadowPass;
		friend ShadowPipeline;

		explicit ShadowPipelineBinding(
			shadow::TracePipelineBinding trace,
			shadow::SpatialVariancePipelineBinding spatial_variance,
			shadow::TemporalDenoisePipelineBinding temporal_denoise,
			shadow::SpatialDenoisePipelineBinding spatial_denoise,
			shadow::UpsamplePipelineBinding upsample
		) :
			trace(std::move(trace)),
			spatial_variance(std::move(spatial_variance)),
			temporal_denoise(std::move(temporal_denoise)),
			spatial_denoise(std::move(spatial_denoise)),
			upsample(std::move(upsample))
		{}

	  public:

		ShadowPipelineBinding(const ShadowPipelineBinding&) = delete;
		ShadowPipelineBinding(ShadowPipelineBinding&&) = default;
		ShadowPipelineBinding& operator=(const ShadowPipelineBinding&) = delete;
		ShadowPipelineBinding& operator=(ShadowPipelineBinding&&) = default;
	};

}
