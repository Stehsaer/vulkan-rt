# Vulkan-RT AGENTS Guidelines & Hints

## Project Overview

Vulkan-RT is an experimental Vulkan glTF renderer, with raytracing capabilities. The project is written using C++23 Modules + Xmake build system.

## Behavior Guidelines

### DO

- DO provide guidance, help user brainstorm and discuss features, review changes
- DO stay focused on the specific task directly instructed by the user
- DO explicitly add comment "AI generated, not verified by human yet" if a file is all vibe generated and not hand-written. The user may remove it after it's reviewed
- DO keep oververbosity low
- DO briefly mention side quests or side discoveries when available
- DO use primary trusted data sources before finding the information by yourself
- DO query package information using specified command
- DO leave all changes uncommitted for human review. DO hint the user to review.
- DO checkout docs at `./doc`
- When running a graphics program, DO inform user and set no timeout for user to interact

### DON'T

- DO NOT run full-disk or overly-broad searches to hunt for files
- DO NOT make git commits or stage files. DO refuse and explain when the user asks you to
- DO NOT edit files or apply fixes when the user only asks you to evaluate, or look for something
- DO NOT dive deep and audit side quests or side discoveries without user's explicit instruction
- DO NOT restate user's instruction too much

### ASK

- ASK the user to check the network or provide proxy server address when network fetch failed
- ASK the user when contradiction in given or gathered information is found
- ASK the user for clarification or guidance if their instruction is too vague to execute

## Commands

### Project

- Configure: `xmake f -m <mode> -y`, where `mode = debug | release`
  - For verbosed output, use `xmake f -m <mode> -vy`
- Build Target: `xmake build <target_name>`
  - For verbosed output, use `xmake build -v <target_name>`
  - To rebuild a target, use `xmake build -r <target_name>`
- Run Target: `xmake run <target_name>`
- Generate compile commands: `xmake project -k compile_commands --lsp=clangd build`
- Formatting: `clice format <file>`. Leaving `<file>` empty formats all files in the project

Solution to known errors/pitfalls:

- Module CRC mismatch: rebuild target
- Module mapper not found: rebuild target

### Queries

- Query xmake info with predefined scripts: `xmake lua <script>`
  - `script/agent/query-package.lua <package_name>`: Query package info
  - `script/agent/list-targets.lua`: List all targets
  - `script/agent/show-target.lua <target_name>`: Query target info
- Query any xmake info: `echo "..." | xmake lua --stdin`
  - Call `import("core.project.config") config.load()` before querying project related inifo
- Query information about symbol: `clice query <operation> <symbol_name>`. See https://docs.clice.io/clice/cli/query
  - `<operation> = symbol-search`: Search for the file containing the given symbol
  - `<operation> = definition`: Look for definition of the given symbol
  - `<operation> = references`: Look for references to the given symbol
- Query file counterpart: `clice query counterparts <file_name>`
- Get lints for the entire repo: `clice lint`. SLOW! Use with caution

## Trusted Data Sources

Assume they are all correct unless contradiction is found.

- Xmake reference at: https://xmake.io/llms.txt
- Vulkan specification at: https://docs.vulkan.org/spec/latest/index.html
- Clice CLI reference at: https://docs.clice.io/clice/cli/overview

## Deepseek Harness

If you are running in Deepseek Harness, note that:

- `/tmp` is isolated across different tool calls.
- In workspace-write mode, `xmake` commands may fail due to that it needs to write readonly `$HOME/.xmake`
- In workspace-write mode, running graphics program WILL fail due to lack of access to real GPUs in the sandbox

Guidelines:

- DO use `build/dsh` as the temporary directory
- To run xmake builds, directly ASK for full access to unlock write access to external directory `$HOME/.xmake`
- DO batch xmake commands for less full-access requests
- To run graphics program or graphics tests, ASK for full access to unlock access to real GPUs
