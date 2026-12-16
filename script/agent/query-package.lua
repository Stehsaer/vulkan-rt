import("core.project.config")
import("core.project.project")

local print_value = import("util.print-value")

function main(package_name)
    config.load()

    local package = project.required_package(package_name)

    if not package then
        raise(string.format("Package '%s' not found"))
    end

    local links = package:get("links")
    local library_files = package:libraryfiles()

    print(string.format("Version: %s", package:version()))
    print(string.format("License: %s", package:license()))
    print(string.format("Require-str: %s", package:requirestr()))
    print(string.format("Install-dir: %s", package:installdir()))
    print_value(package:get("links"), "Link: %s", "Links:")
    print_value(package:libraryfiles(), "Library: %s", "Libraries:")
end