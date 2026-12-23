find_package(Vulkan REQUIRED)

find_program(SLANGC_EXECUTABLE NAMES slangc HINTS "$ENV{VULKAN_SDK}/bin" "${Vulkan_ROOT}/bin")
if(NOT SLANGC_EXECUTABLE)
    message(FATAL_ERROR "slangc was not found. Install the Vulkan SDK or set VULKAN_SDK.")
endif()

set(EXAMPLE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/src/basic/24_loading_models")
set(SHADER_BINARY "${EXAMPLE_OUTPUT_DIRECTORY}/slang.spv")
add_custom_command(
    OUTPUT "${SHADER_BINARY}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${EXAMPLE_OUTPUT_DIRECTORY}"
    COMMAND "${SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shader/shader.slang"
            -target spirv -profile spirv_1_4 -emit-spirv-directly
            -fvk-use-entrypoint-name -entry vertMain -entry fragMain -o "${SHADER_BINARY}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shader/shader.slang"
    VERBATIM)

add_executable(loading_models
    main.cpp src/commandBuffer.cpp src/graphicsPipeline.cpp src/device.cpp src/swapchain.cpp
    src/vulkan_instance.cpp src/window.cpp src/buffer.cpp src/descriptorSets.cpp src/textureImage.cpp src/depthBuffer.cpp src/modelLoader.cpp "${SHADER_BINARY}")
set_target_properties(loading_models PROPERTIES OUTPUT_NAME "24_loading_models" RUNTIME_OUTPUT_DIRECTORY "$<1:${EXAMPLE_OUTPUT_DIRECTORY}>")
target_compile_features(loading_models PRIVATE cxx_std_20)
target_include_directories(loading_models PRIVATE include "${CMAKE_SOURCE_DIR}/include")
target_compile_definitions(loading_models PRIVATE VULKAN_HPP_NO_STRUCT_CONSTRUCTORS)
if(VULKAN_ENABLE_VALIDATION)
    target_compile_definitions(loading_models PRIVATE VULKAN_ENABLE_VALIDATION)
endif()
target_link_libraries(loading_models PRIVATE glfw Vulkan::Vulkan glm::glm tinyobjloader)
if(MSVC)
    target_compile_options(loading_models PRIVATE /W4 /permissive-)
else()
    target_compile_options(loading_models PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Copy the OBJ, its material library, and texture beside the executable.
set(MODEL_ASSET_DIRECTORY "${CMAKE_SOURCE_DIR}/assets/viking_room")
set(MODEL_ASSETS)
foreach(ASSET_NAME IN ITEMS viking_room.obj viking_room.mtl viking_room.png)
    set(ASSET_SOURCE "${MODEL_ASSET_DIRECTORY}/${ASSET_NAME}")
    set(ASSET_OUTPUT "${EXAMPLE_OUTPUT_DIRECTORY}/${ASSET_NAME}")
    add_custom_command(
        OUTPUT "${ASSET_OUTPUT}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${EXAMPLE_OUTPUT_DIRECTORY}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${ASSET_SOURCE}" "${ASSET_OUTPUT}"
        DEPENDS "${ASSET_SOURCE}"
        VERBATIM)
    list(APPEND MODEL_ASSETS "${ASSET_OUTPUT}")
endforeach()
add_custom_target(loading_models_assets DEPENDS ${MODEL_ASSETS})
add_dependencies(loading_models loading_models_assets)
