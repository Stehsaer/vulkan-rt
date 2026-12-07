add_requires("tinyobjloader v2.0.0rc13")

-- Wavefront obj loading library
target("model.wavefront")
	set_kind("static")

	add_files("src/**.cpp")
	add_files("obj.cppm", {public = true})
	add_files("module/**.cppm")

	add_deps("model", {public = true})
	add_packages("tinyobjloader")
	add_packages("libcoro", {public = true})
