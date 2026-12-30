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

| Project | Target | Description |
| --- | --- | --- |
| `src/basic/00_hello_world` | `hello_world` | Minimal C++20 program that verifies the project builds. |
| `src/basic/01_creating_window` | `creating_window` | Creates a non-resizable GLFW window for the Vulkan tutorial. |
| `src/basic/02_creating_instance` | `creating_instance` | Creates a Vulkan instance using Vulkan-Hpp RAII and GLFW extensions. |
| `src/basic/03_validation_layer` | `validation_layer` | Enables the Khronos validation layer and reports warnings/errors through a debug messenger. |
| `src/basic/04_device_capability_check` | `device_capability_check` | Selects a physical device that supports Vulkan 1.3, graphics queues, swapchain, and required features. |
| `src/basic/05_logical_device` | `logical_device` | Creates a logical device and retrieves its graphics queue. |
| `src/basic/06_window_surface` | `window_surface` | Creates a GLFW window surface and selects a queue that supports graphics and presentation. |
| `src/basic/07_swapchain` | `swapchain` | Queries swap-chain support and creates a presentation swap chain for the window surface. |
| `src/basic/08_image_view` | `image_view` | Creates color image views for every image in the swap chain. |
| `src/basic/09_refactor` | `refactor` | Refactors the Vulkan setup into reusable classes. |
| `src/basic/10_shader_modules` | `shader_modules` | Loads Vulkan shader modules compiled from a single Slang shader file. |
| `src/basic/11_graphic_pipeline` | `graphic_pipeline` | Creates a graphics pipeline using dynamic rendering and the Slang shaders. |
| `src/basic/12_command_buffer` | `command_buffer` | Creates a command pool, allocates a primary command buffer, and records dynamic-rendering triangle commands. |
| `src/basic/13_rendering_presentation` | `rendering_presentation` | Acquires swap-chain images, submits recorded triangle commands, and presents each frame with validation-enabled synchronization. |
| `src/basic/14_frame_in_flight` | `frames_in_flight` | Uses two frame slots with per-frame fences and acquire semaphores, plus per-image presentation semaphores and in-flight tracking. |
| `src/basic/15_swapchain_recreation` | `swapchain_recreation` | Recreates swap-chain resources when the window is resized, minimized, or the surface reports an outdated or suboptimal swap chain. |
| `src/basic/16_vertex_input` | `vertex_input` | Supplies interleaved position and color values from `TriangleExample` through a vertex buffer and pipeline input descriptions. |
| `src/basic/17_vertex_buffer` | `vertex_buffer` | Allocates host-visible, host-coherent vertex memory, copies the interleaved vertex data into it, and draws from that buffer. |
| `src/basic/18_staging_buffer` | `staging_buffer` | Uploads interleaved vertex data from a host-visible staging buffer to device-local vertex memory before drawing. |
| `src/basic/19_index_buffer` | `index_buffer` | Uploads vertex and 16-bit index data through staging buffers into device-local memory, then draws a rectangle from four shared vertices. |
| `src/basic/20_descriptor_and_uniform_buffer` | `descriptor_and_uniform_buffer` | Updates per-frame model, view, and projection matrices and binds them to the vertex shader through descriptor sets. |
| `src/basic/21_images` | `images` | Decodes a texture with stb_image, uploads it through a staging buffer, and transitions the GPU image for shader reads. |
| `src/basic/22_image_sampler` | `image_sampler` | Renders a rotating textured rectangle by passing UVs to the fragment shader and sampling through a combined image sampler. |
| `src/basic/23_depth_buffer` | `depth_buffer` | Renders overlapping textured planes with depth testing and writing, recreating depth attachments when the window resizes. |
| `src/basic/24_loading_models` | `loading_models` | Loads and deduplicates a textured OBJ with tinyobjloader, then renders it with depth testing. |
| `src/basic/25_loading_gltf` | `loading_gltf` | Loads a textured glTF mesh with tinygltf and selects the OBJ or glTF reader by file extension. |

To build and run Sample 25 on macOS or Linux, use

```bash
cmake --build build --target loading_gltf
./build/src/basic/25_loading_gltf/25_loading_gltf
```

Sample 25 loads one indexed triangle primitive with a base color texture. Scene transforms and multiple materials are reserved for later samples.

New examples will be added under `src`, ordered by number. For example:

```text
src/
└── basic/
    ├── 00_hello_world/
    ├── 01_instance_creation/
    └── 02_validation_layers/
```

## License

Original code in this repository is licensed under the [MIT License](LICENSE).

Third-party code and dependencies retain their respective licenses and copyright notices. This license does not override upstream license terms.

The [Viking room model](assets/viking_room/ATTRIBUTION.md) is licensed under CC BY 4.0.

[BoxTextured](assets/box_textured/README.md) is © 2017 Cesium and licensed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The Cesium logo is a trademark of Cesium. See the [model license](assets/box_textured/LICENSE.md) for details.
