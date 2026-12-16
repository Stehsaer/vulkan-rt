import("core.project.config")
import("core.project.project")

function main()
    config.load()

    for targetname, target in pairs(project.targets()) do
        print(string.format("%s", targetname))
        print(string.format("- Kind: %s", target:kind()))
        print(string.format("- Scriptdir: %s", path.relative(target:scriptdir(), os.projectdir())))
    end
end