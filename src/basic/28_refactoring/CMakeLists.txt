find_package(Vulkan REQUIRED)
find_program(SLANGC_EXECUTABLE NAMES slangc HINTS "$ENV{VULKAN_SDK}/bin" "${Vulkan_ROOT}/bin")
if(NOT SLANGC_EXECUTABLE)
    message(FATAL_ERROR "slangc was not found. Install the Vulkan SDK or set VULKAN_SDK.")
endif()

set(EXAMPLE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/src/basic/28_refactoring")
set(SHADER_BINARY "${EXAMPLE_OUTPUT_DIRECTORY}/slang.spv")

add_custom_command(
    OUTPUT "${SHADER_BINARY}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${EXAMPLE_OUTPUT_DIRECTORY}"
    COMMAND "${SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shader/shader.slang"
            -target spirv -profile spirv_1_4 -emit-spirv-directly
            -fvk-use-entrypoint-name -entry vertMain -entry fragMain -o "${SHADER_BINARY}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shader/shader.slang"
    VERBATIM)

file(GLOB_RECURSE ENGINE_SOURCES CONFIGURE_DEPENDS src/engine/*.cpp src/application/*.cpp)
add_executable(refactoring main.cpp ${ENGINE_SOURCES} "${SHADER_BINARY}")
set_target_properties(refactoring PROPERTIES OUTPUT_NAME "28_refactoring"
    RUNTIME_OUTPUT_DIRECTORY "$<1:${EXAMPLE_OUTPUT_DIRECTORY}>")
target_compile_features(refactoring PRIVATE cxx_std_20)
target_include_directories(refactoring PRIVATE
    include/application include/engine/core include/engine/platform include/engine/renderer
    include/engine/vulkan include/engine/scene include/engine/assets include/engine/logging "${CMAKE_SOURCE_DIR}/include")
target_compile_definitions(refactoring PRIVATE VULKAN_HPP_NO_STRUCT_CONSTRUCTORS)
if(VULKAN_ENABLE_VALIDATION)
    target_compile_definitions(refactoring PRIVATE VULKAN_ENABLE_VALIDATION)
endif()
target_link_libraries(refactoring PRIVATE glfw Vulkan::Vulkan glm::glm tinyobjloader tinygltf)
if(MSVC)
    target_compile_options(refactoring PRIVATE /W4 /permissive-)
else()
    target_compile_options(refactoring PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_custom_target(refactoring_assets
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "${CMAKE_SOURCE_DIR}/assets/lowpoly_city"
            "${EXAMPLE_OUTPUT_DIRECTORY}/lowpoly_city"
    VERBATIM)
add_dependencies(refactoring refactoring_assets)
