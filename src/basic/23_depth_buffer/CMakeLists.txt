find_package(Vulkan REQUIRED)

find_program(SLANGC_EXECUTABLE NAMES slangc HINTS "$ENV{VULKAN_SDK}/bin" "${Vulkan_ROOT}/bin")
if(NOT SLANGC_EXECUTABLE)
    message(FATAL_ERROR "slangc was not found. Install the Vulkan SDK or set VULKAN_SDK.")
endif()

set(EXAMPLE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/src/basic/23_depth_buffer")
set(SHADER_BINARY "${EXAMPLE_OUTPUT_DIRECTORY}/slang.spv")
add_custom_command(
    OUTPUT "${SHADER_BINARY}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${EXAMPLE_OUTPUT_DIRECTORY}"
    COMMAND "${SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shader/shader.slang"
            -target spirv -profile spirv_1_4 -emit-spirv-directly
            -fvk-use-entrypoint-name -entry vertMain -entry fragMain -o "${SHADER_BINARY}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shader/shader.slang"
    VERBATIM)

add_executable(depth_buffer
    main.cpp src/commandBuffer.cpp src/graphicsPipeline.cpp src/device.cpp src/swapchain.cpp
    src/vulkan_instance.cpp src/window.cpp src/buffer.cpp src/descriptorSets.cpp src/textureImage.cpp src/depthBuffer.cpp "${SHADER_BINARY}")
set_target_properties(depth_buffer PROPERTIES OUTPUT_NAME "23_depth_buffer" RUNTIME_OUTPUT_DIRECTORY "$<1:${EXAMPLE_OUTPUT_DIRECTORY}>")
target_compile_features(depth_buffer PRIVATE cxx_std_20)
target_include_directories(depth_buffer PRIVATE include "${CMAKE_SOURCE_DIR}/include")
target_compile_definitions(depth_buffer PRIVATE VULKAN_HPP_NO_STRUCT_CONSTRUCTORS)
if(VULKAN_ENABLE_VALIDATION)
    target_compile_definitions(depth_buffer PRIVATE VULKAN_ENABLE_VALIDATION)
endif()
target_link_libraries(depth_buffer PRIVATE glfw Vulkan::Vulkan glm::glm)
if(MSVC)
    target_compile_options(depth_buffer PRIVATE /W4 /permissive-)
else()
    target_compile_options(depth_buffer PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Keep the texture beside the executable, including when the source asset changes.
set(TEXTURE_SOURCE "${CMAKE_SOURCE_DIR}/assets/texture.jpg")
set(TEXTURE_OUTPUT "${EXAMPLE_OUTPUT_DIRECTORY}/texture.jpg")
add_custom_command(
    OUTPUT "${TEXTURE_OUTPUT}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${EXAMPLE_OUTPUT_DIRECTORY}"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${TEXTURE_SOURCE}" "${TEXTURE_OUTPUT}"
    DEPENDS "${TEXTURE_SOURCE}"
    VERBATIM)
add_custom_target(depth_buffer_texture DEPENDS "${TEXTURE_OUTPUT}")
add_dependencies(depth_buffer depth_buffer_texture)
