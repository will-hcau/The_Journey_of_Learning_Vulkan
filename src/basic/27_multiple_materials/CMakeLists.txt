find_package(Vulkan REQUIRED)

find_program(SLANGC_EXECUTABLE NAMES slangc HINTS "$ENV{VULKAN_SDK}/bin" "${Vulkan_ROOT}/bin")
if(NOT SLANGC_EXECUTABLE)
    message(FATAL_ERROR "slangc was not found. Install the Vulkan SDK or set VULKAN_SDK.")
endif()

set(EXAMPLE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/src/basic/27_multiple_materials")
set(SHADER_BINARY "${EXAMPLE_OUTPUT_DIRECTORY}/slang.spv")
add_custom_command(
    OUTPUT "${SHADER_BINARY}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${EXAMPLE_OUTPUT_DIRECTORY}"
    COMMAND "${SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shader/shader.slang"
            -target spirv -profile spirv_1_4 -emit-spirv-directly
            -fvk-use-entrypoint-name -entry vertMain -entry fragMain -o "${SHADER_BINARY}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shader/shader.slang"
    VERBATIM)

add_executable(multiple_materials
    main.cpp src/commandBuffer.cpp src/graphicsPipeline.cpp src/device.cpp src/swapchain.cpp
    src/vulkan_instance.cpp src/window.cpp src/buffer.cpp src/descriptorSets.cpp src/textureImage.cpp src/depthBuffer.cpp src/modelLoader.cpp src/modelLoaderObj.cpp src/modelLoaderGltf.cpp "${SHADER_BINARY}")
set_target_properties(multiple_materials PROPERTIES OUTPUT_NAME "27_multiple_materials" RUNTIME_OUTPUT_DIRECTORY "$<1:${EXAMPLE_OUTPUT_DIRECTORY}>")
target_compile_features(multiple_materials PRIVATE cxx_std_20)
target_include_directories(multiple_materials PRIVATE include "${CMAKE_SOURCE_DIR}/include")
target_compile_definitions(multiple_materials PRIVATE VULKAN_HPP_NO_STRUCT_CONSTRUCTORS)
if(VULKAN_ENABLE_VALIDATION)
    target_compile_definitions(multiple_materials PRIVATE VULKAN_ENABLE_VALIDATION)
endif()
target_link_libraries(multiple_materials PRIVATE glfw Vulkan::Vulkan glm::glm tinyobjloader tinygltf)
if(MSVC)
    target_compile_options(multiple_materials PRIVATE /W4 /permissive-)
else()
    target_compile_options(multiple_materials PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Preserve the original glTF directory structure and attribution.
set(MODEL_ASSET_DIRECTORY "${CMAKE_SOURCE_DIR}/assets/lowpoly_city")
add_custom_target(multiple_materials_assets
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "${MODEL_ASSET_DIRECTORY}" "${EXAMPLE_OUTPUT_DIRECTORY}/lowpoly_city"
    VERBATIM)
add_dependencies(multiple_materials multiple_materials_assets)
