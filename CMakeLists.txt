cmake_minimum_required(VERSION 3.24)

project(TheJourneyOfLearningVulkan VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

# CMake cannot safely open an interactive prompt during a normal configure.
# The cache entry is therefore the first-time "question"; it is remembered
# in CMakeCache.txt after the first configure.
set(VULKAN_SDK_PATH "" CACHE PATH
    "Path to the Vulkan SDK installation (for example /path/to/1.4.xxx)")
if(NOT VULKAN_SDK_PATH AND DEFINED ENV{VULKAN_SDK})
    set(VULKAN_SDK_PATH "$ENV{VULKAN_SDK}" CACHE PATH
        "Path to the Vulkan SDK installation" FORCE)
endif()

if(VULKAN_SDK_PATH)
    set(Vulkan_ROOT "${VULKAN_SDK_PATH}")
    list(APPEND CMAKE_PREFIX_PATH "${VULKAN_SDK_PATH}")
endif()

# Build all tutorial dependencies from source and keep them out of the
# repository. They are downloaded into CMake's dependency directory.
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

FetchContent_Declare(glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.4
    GIT_SHALLOW TRUE
)
FetchContent_Declare(glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG 1.0.1
    GIT_SHALLOW TRUE
)
FetchContent_Declare(tinyobjloader
    GIT_REPOSITORY https://github.com/tinyobjloader/tinyobjloader.git
    GIT_TAG release
    GIT_SHALLOW TRUE
)
FetchContent_Declare(tinygltf
    GIT_REPOSITORY https://github.com/syoyo/tinygltf.git
    GIT_TAG v2.9.5
    GIT_SHALLOW TRUE
)

# Build tinygltf as a static library without its standalone examples or install rules.
set(TINYGLTF_HEADER_ONLY OFF CACHE BOOL "" FORCE)
set(TINYGLTF_BUILD_LOADER_EXAMPLE OFF CACHE BOOL "" FORCE)
set(TINYGLTF_BUILD_GL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(TINYGLTF_BUILD_VALIDATOR_EXAMPLE OFF CACHE BOOL "" FORCE)
set(TINYGLTF_BUILD_BUILDER_EXAMPLE OFF CACHE BOOL "" FORCE)
set(TINYGLTF_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(TINYGLTF_INSTALL OFF CACHE BOOL "" FORCE)

# GLM 1.0.1 declares an older CMake minimum. Apply a compatibility floor
# while configuring it with newer CMake releases.
FetchContent_MakeAvailable(glfw tinyobjloader)
if(CMAKE_VERSION VERSION_GREATER_EQUAL 4.0)
    set(CMAKE_POLICY_VERSION_MINIMUM 3.10)
endif()
FetchContent_MakeAvailable(glm tinygltf)
unset(CMAKE_POLICY_VERSION_MINIMUM)

# tinygltf v2.9.5's bundled JSON header uses a literal-operator spelling
# deprecated by Clang. Keep the suppression scoped to the dependency.
if(CMAKE_CXX_COMPILER_ID MATCHES "^(AppleClang|Clang)$")
    include(CheckCXXCompilerFlag)
    check_cxx_compiler_flag("-Wno-deprecated-literal-operator" HAS_NO_DEPRECATED_LITERAL_OPERATOR)
    if(HAS_NO_DEPRECATED_LITERAL_OPERATOR)
        target_compile_options(tinygltf PRIVATE -Wno-deprecated-literal-operator)
    endif()
endif()

add_subdirectory(src)

target_link_libraries(loading_models PRIVATE tinygltf)
