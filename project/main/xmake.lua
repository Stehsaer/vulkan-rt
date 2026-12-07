add_requires("tinyobjloader v2.0.0rc13")

target("main")
	set_kind("binary")

	add_deps(
		"common",
		"image",
		"graphics.common",
		"graphics.platform.windowed",
		"model.wavefront",
		"model.gltf",
		"render"
	)
	
	add_files("src/**.cpp")
	add_files("asset/**", {rule = "utils.bin2obj"})
	add_files("module/**.cppm")

	add_packages("tinyobjloader", "argparse", "nlohmann_json")
