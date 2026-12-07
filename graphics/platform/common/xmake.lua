target("graphics.platform.common")
	set_kind("static")

	add_files("src/**.cpp")
	add_files("**.cppm", {public = true})
	
	add_packages("vulkan-hpp", {public = true})
	add_deps("graphics.common", {public = true})