# Note: FetchContent_MakeAvailable requires CMake 3.14
cmake_minimum_required(VERSION 3.14)

project(graphics-playground
    VERSION 0.0.1
    DESCRIPTION "Graphics playground"
    LANGUAGES CXX)

# Let's enable C++17
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (EMSCRIPTEN)
    add_compile_options(
        $<$<CONFIG:MinSizeRel>:-Oz>
        $<$<CONFIG:Debug>:-gsource-map>)
endif ()

include(FetchContent)

# Enable verbose FetchContent output
set(FETCHCONTENT_QUIET OFF)

# Box3D
# https://github.com/erincatto/box3d
add_subdirectory(third_party/box3d)

# Dear ImGui
# https://github.com/ocornut/imgui
add_subdirectory(third_party/imgui)

# Corrade
# https://github.com/mosra/corrade
add_subdirectory(third_party/corrade)

# Magnum
# https://github.com/mosra/magnum
add_subdirectory(third_party/magnum)

# Magnum integration libraries
# https://github.com/mosra/magnum-integration
add_subdirectory(third_party/magnum-integration)

add_subdirectory(src)
