# Vulkan RT

Personal experimental vulkan ray-tracing project. Currently WIP.

## Features

- Supports glTF model
- Indirect rendering with GPU frustum culling
- Deferred rendering, PBR supported
- Fine-tuned auto exposure, prioritizes bright areas
- Raytraced soft-shadow

## Gallery

### Bistro

> - **Commit**: `796ff0ce2f3945592b569153bf6de2b2db35a429`
> - Captured using RenderDoc, excluding UI
> - **Source**: https://developer.nvidia.com/orca/amazon-lumberyard-bistro, converted to glTF using Blender

![bistro](gallery/bistro-20260908.jpg)

### San Miguel

> - **Commit**: `796ff0ce2f3945592b569153bf6de2b2db35a429`
> - Captured using RenderDoc, excluding UI
> - **Source**: glTF model from Bevy Discord server

![san-miguel](gallery/san-miguel-20260908.jpg)

## Requirements

> [!Note]
> Developer's hardware and environment setup:
>
> - **OS**: Debian GNU/Linux testing
> - **GPU**: Nvidia RTX 4060 Laptop

### Running

**OS**:

- Windows 11 or newer
- Linux with adequate Vulkan support (See below)

**GPU**:

- Supports Vulkan 1.4+
- Supports Vulkan hardware raytracing
- See [`context.cppm`](graphics/common/module/common/context.cppm) for detailed requirements

### Building

In addition to requirements for running:

- Xmake build system ([Installation Guide](https://xmake.io/guide/quick-start.html#installation))
- Slang Compiler 2026.8+ ([Download Link](https://github.com/shader-slang/slang/releases))
- Clang-format >= 22
- C++23 compatible compiler
    - Known to work:
        - GCC >= 15
        - MSVC >= 14.51
    - Known to not work:
        - Clang <= 22 (lacks `views::chunk`/`views::slide` support)

### Note

#### Commit Rewrite (2026-12-08)

All commits in this repository are updated with `git filter-repo` and removed emoji, no longer following gitmoji convention. Related commit hashes in documentations are also updated
