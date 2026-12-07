target("graphics.common")
	set_kind("static")

	add_files("src/**.cpp")
	add_files("**.cppm", {public = true})

	add_packages("vulkan-memory-allocator", "vulkan-hpp", {public = true})
	add_deps("common", "image", {public = true})