cmake_minimum_required(VERSION 3.20)
project(VulkanVREngine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 1. Core Dependencies (Vulkan, GLFW, OpenXR)
find_package(Vulkan REQUIRED)
find_package(glfw3 REQUIRED)
find_package(OpenXR REQUIRED)
find_package(glm REQUIRED)

# 2. Build Jolt Physics directly from your vendored JoltPhysics/ folder
set(JPH_PROFILE_ENABLED ON CACHE BOOL "" FORCE)
set(JPH_DEBUG_RENDERER ON CACHE BOOL "" FORCE)
set(JPH_OBJECT_STREAM ON CACHE BOOL "" FORCE)
set(CPP_EXCEPTIONS_ENABLED OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

# Disable Jolt's sample apps, unit tests, and benchmarks so only libJolt builds
set(TARGET_UNIT_TESTS OFF CACHE BOOL "" FORCE)
set(TARGET_HELLO_WORLD OFF CACHE BOOL "" FORCE)
set(TARGET_PERFORMANCE_TEST OFF CACHE BOOL "" FORCE)
set(TARGET_SAMPLES OFF CACHE BOOL "" FORCE)
set(TARGET_VIEWER OFF CACHE BOOL "" FORCE)

add_subdirectory(JoltPhysics/Build)

# 3. Locate Slang Shader Compiler
find_program(SLANGC_EXECUTABLE slangc REQUIRED HINTS /opt/shader-slang-bin/bin $ENV{VULKAN_SDK}/bin)
set(SHADER_SRC "${CMAKE_CURRENT_SOURCE_DIR}/shader.slang")
set(SHADER_OUT "$<TARGET_FILE_DIR:vulkan_vr_game_app>/shaders/slang.spv")

# 4. Engine Executable
add_executable(vulkan_vr_game_app
    main.cpp
    render.cpp
    physics.cpp
    spatial.cpp
)

# 5. Compile Slang Shader & Copy Runtime Assets (textures/ and models/)
add_custom_command(TARGET vulkan_vr_game_app POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
            "$<TARGET_FILE_DIR:vulkan_vr_game_app>/shaders"
    COMMAND "${SLANGC_EXECUTABLE}" "${SHADER_SRC}"
            -target spirv
            -profile spirv_1_6
            -emit-spirv-directly
            -Wno-41012
            -fvk-use-entrypoint-name
            -entry vertMain
            -entry fragMain
            -o "${SHADER_OUT}"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/textures"
            "$<TARGET_FILE_DIR:vulkan_vr_game_app>/textures"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/models"
            "$<TARGET_FILE_DIR:vulkan_vr_game_app>/models"
    COMMENT "Compiling Slang shader and copying runtime assets to build directory"
    VERBATIM
)

target_include_directories(vulkan_vr_game_app PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/JoltPhysics")
target_link_libraries(vulkan_vr_game_app PRIVATE
    Jolt
    glfw
    Vulkan::Vulkan
    OpenXR::openxr_loader
    glm::glm
)

# Relative runtime path so the binary runs cleanly from the build directory on any OS
target_compile_definitions(vulkan_vr_game_app PRIVATE SPV_SHADER_PATH="shaders/slang.spv")

# Cross-platform Release optimizations
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(vulkan_vr_game_app PRIVATE $<$<CONFIG:Release>:-O3 -march=x86-64-v3>)
elseif(MSVC)
    target_compile_options(vulkan_vr_game_app PRIVATE $<$<CONFIG:Release>:/O2 /arch:AVX2>)
endif()
