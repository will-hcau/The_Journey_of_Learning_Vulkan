# The Journey of Learning Vulkan

This is a CMake-based educational project containing small C++20 examples for learning Vulkan, from basic setup through instance creation, validation layers, swapchains, pipelines, and rendering.

## Requirements

- CMake 3.24 or newer
- A C++20 compiler
- Git
- Vulkan SDK (recommended for Vulkan examples)

The project downloads and builds GLFW, GLM, tinyobjloader, and tinygltf from source using CMake's `FetchContent`. No separate installation of these libraries is required.

## Setup and build

Configure the project from its root directory:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
```

If the `VULKAN_SDK` environment variable is not already set, provide the SDK path during configuration:

```bash
cmake -S . -B build \
  -DVULKAN_SDK_PATH=/path/to/vulkan-sdk \
  -DCMAKE_BUILD_TYPE=Debug
```

The SDK path is saved in `build/CMakeCache.txt`, so it only needs to be specified once for a build directory.

Build the whole project with:

```bash
cmake --build build --parallel
```

The first build downloads and compiles the third-party libraries, so it may take a little longer than later builds.

## Build one project

Each example is a separate CMake target. To build only the hello-world example:

```bash
cmake --build build --target hello_world
```

Run it with:

```bash
./build/src/basic/00_hello_world
```

To see all available CMake targets:

```bash
cmake --build build --target help
```

## Available projects

- **00 Hello world** (`hello_world`) — Minimal C++20 program that verifies the project builds.
- **01 Creating a window** (`creating_window`) — Creates a non-resizable GLFW window for the Vulkan tutorial.
- **02 Creating an instance** (`creating_instance`) — Creates a Vulkan instance using Vulkan-Hpp RAII and GLFW extensions.
- **03 Validation layers** (`validation_layer`) — Enables the Khronos validation layer and reports warnings/errors through a debug messenger.
- **04 Device capability checks** (`device_capability_check`) — Selects a physical device that supports Vulkan 1.3, graphics queues, swapchain, and required features.
- **05 Logical device** (`logical_device`) — Creates a logical device and retrieves its graphics queue.
- **06 Window surface** (`window_surface`) — Creates a GLFW window surface and selects a queue that supports graphics and presentation.
- **07 Swapchain** (`swapchain`) — Queries swap-chain support and creates a presentation swap chain for the window surface.
- **08 Image views** (`image_view`) — Creates color image views for every image in the swap chain.
- **09 Refactoring** (`refactor`) — Refactors the Vulkan setup into reusable classes.
- **10 Shader modules** (`shader_modules`) — Loads Vulkan shader modules compiled from a single Slang shader file.
- **11 Graphics pipeline** (`graphic_pipeline`) — Creates a graphics pipeline using dynamic rendering and the Slang shaders.
- **12 Command buffers** (`command_buffer`) — Creates a command pool, allocates a primary command buffer, and records dynamic-rendering triangle commands.
- **13 Rendering and presentation** (`rendering_presentation`) — Acquires swap-chain images, submits recorded triangle commands, and presents each frame with validation-enabled synchronization.
- **14 Frames in flight** (`frames_in_flight`) — Uses two frame slots with per-frame fences and acquire semaphores, plus per-image presentation semaphores and in-flight tracking.
- **15 Swapchain recreation** (`swapchain_recreation`) — Recreates swap-chain resources when the window is resized, minimized, or the surface reports an outdated or suboptimal swap chain.
- **16 Vertex input** (`vertex_input`) — Supplies interleaved position and color values from `TriangleExample` through a vertex buffer and pipeline input descriptions.
- **17 Vertex buffers** (`vertex_buffer`) — Allocates host-visible, host-coherent vertex memory, copies the interleaved vertex data into it, and draws from that buffer.
- **18 Staging buffers** (`staging_buffer`) — Uploads interleaved vertex data from a host-visible staging buffer to device-local vertex memory before drawing.
- **19 Index buffers** (`index_buffer`) — Uploads vertex and 16-bit index data through staging buffers into device-local memory, then draws a rectangle from four shared vertices.
- **20 Descriptors and uniform buffers** (`descriptor_and_uniform_buffer`) — Updates per-frame model, view, and projection matrices and binds them to the vertex shader through descriptor sets.
- **21 Images** (`images`) — Decodes a texture with stb_image, uploads it through a staging buffer, and transitions the GPU image for shader reads.
- **22 Image samplers** (`image_sampler`) — Renders a rotating textured rectangle by passing UVs to the fragment shader and sampling through a combined image sampler.
- **23 Depth buffering** (`depth_buffer`) — Renders overlapping textured planes with depth testing and writing, recreating depth attachments when the window resizes.
- **24 Loading OBJ models** (`loading_models`) — Loads and deduplicates a textured OBJ with tinyobjloader, then renders it with depth testing.
- **25 Loading glTF models** (`loading_gltf`) — Loads a textured glTF mesh with tinygltf and selects the OBJ or glTF reader by file extension.
- **26 Scene transforms** (`scene_transforms`) — Traverses glTF nodes and sends each world matrix to the vertex shader using a push constant.
- **27 Multiple materials** (`multiple_materials`) — Renders the Lowpoly City glTF scene with per-material base color textures and factors.
- **28 Refactoring** (`refactoring`) — Organizes the renderer and application into an extensible engine foundation.
- **29 Mipmaps** (`mipmaps`) — Demonstrates Vulkan mip generation on a repeating checkerboard glTF plane from the top-level assets folder, with tiling capability checks and a single-level fallback.
- **30 MSAA** (`msaa`) — Renders the Lowpoly City with multisampled color and depth attachments, then resolves the color image for presentation.

## License

Original code in this repository is licensed under the [MIT License](LICENSE).

Third-party code and dependencies retain their respective licenses and copyright notices. This license does not override upstream license terms.

The [Viking room model](assets/viking_room/ATTRIBUTION.md) is licensed under CC BY 4.0.

[BoxTextured](assets/box_textured/README.md) is © 2017 Cesium and licensed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The Cesium logo is a trademark of Cesium. See the [model license](assets/box_textured/LICENSE.md) for details.
