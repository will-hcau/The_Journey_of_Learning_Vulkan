find_package(Vulkan REQUIRED)

find_program(SLANGC_EXECUTABLE NAMES slangc HINTS "$ENV{VULKAN_SDK}/bin" "${Vulkan_ROOT}/bin")
if(NOT SLANGC_EXECUTABLE)
    message(FATAL_ERROR "slangc was not found. Install the Vulkan SDK or set VULKAN_SDK.")
endif()

set(EXAMPLE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/src/basic/22_image_sampler")
set(SHADER_BINARY "${EXAMPLE_OUTPUT_DIRECTORY}/slang.spv")
add_custom_command(
    OUTPUT "${SHADER_BINARY}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${EXAMPLE_OUTPUT_DIRECTORY}"
    COMMAND "${SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shader/shader.slang"
            -target spirv -profile spirv_1_4 -emit-spirv-directly
            -fvk-use-entrypoint-name -entry vertMain -entry fragMain -o "${SHADER_BINARY}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shader/shader.slang"
    VERBATIM)

add_executable(image_sampler
    main.cpp src/commandBuffer.cpp src/graphicsPipeline.cpp src/device.cpp src/swapchain.cpp
    src/vulkan_instance.cpp src/window.cpp src/buffer.cpp src/descriptorSets.cpp src/textureImage.cpp "${SHADER_BINARY}")
set_target_properties(image_sampler PROPERTIES OUTPUT_NAME "22_image_sampler" RUNTIME_OUTPUT_DIRECTORY "$<1:${EXAMPLE_OUTPUT_DIRECTORY}>")
target_compile_features(image_sampler PRIVATE cxx_std_20)
target_include_directories(image_sampler PRIVATE include "${CMAKE_SOURCE_DIR}/include")
target_compile_definitions(image_sampler PRIVATE VULKAN_HPP_NO_STRUCT_CONSTRUCTORS)
if(VULKAN_ENABLE_VALIDATION)
    target_compile_definitions(image_sampler PRIVATE VULKAN_ENABLE_VALIDATION)
endif()
target_link_libraries(image_sampler PRIVATE glfw Vulkan::Vulkan glm::glm)
if(MSVC)
    target_compile_options(image_sampler PRIVATE /W4 /permissive-)
else()
    target_compile_options(image_sampler PRIVATE -Wall -Wextra -Wpedantic)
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
add_custom_target(image_sampler_texture DEPENDS "${TEXTURE_OUTPUT}")
add_dependencies(image_sampler image_sampler_texture)
