add_requires("meshoptimizer v0.25")
add_requires("mikktspace 2020.03.26")

-- 3D model interface
target("model")
	set_kind("static")

	add_files("src/*.cpp")
	add_files("model.cppm", "module/*.cppm", {public = true})

	add_deps("common", "image")
	add_packages("meshoptimizer", "mio", "mikktspace")
target_end()

-- target("model.test")
-- 	set_kind("binary")
-- 	set_default(false)

-- 	add_deps("model")
-- 	add_packages("doctest")
-- 	set_group("test")

-- 	add_files("test/*.cpp")
-- target_end()

includes("gltf", "wavefront")