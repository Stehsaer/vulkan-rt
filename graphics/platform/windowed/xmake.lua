target("graphics.platform.windowed")
	set_kind("static")

	add_files("src/**.cpp")
	add_files("**.cppm", {public = true})

	add_deps("graphics.platform.common")
	add_deps("graphics.common", {public = true})
	
	add_packages(
		"vulkan-hpp",
		"libsdl3",
		"glm",
		"imgui",
		{public = true}
	)