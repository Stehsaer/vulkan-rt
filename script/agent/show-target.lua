import("core.project.config")
import("core.project.project")
import("core.tool.compiler")

local print_value = import("util.print-value")

function main(target_name)
    config.load()

    local target = project.target(target_name)
    if not target then
        raise(string.format("Target '%s' not found", target_name))
    end

    print(string.format("Name: %s", target_name))
    print(string.format("Kind: %s", target:kind()))
    print(string.format("Target-File: %s", target:targetfile()))
    print(string.format("Autogen-Dir: %s", target:autogendir()))
    
    print("Files:")
    for _, v in ipairs(target:get("files")) do
        local is_public = target:extraconf("files", v, "public")
        print(string.format("- (%s) %s", is_public and "public" or "private", v))
    end

    print("Packages:")
    for name, _ in pairs(target:pkgs()) do
        print("- %s", name)
    end
end