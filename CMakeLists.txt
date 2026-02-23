cmake_minimum_required(VERSION 3.16)
project(starbound_procedural_clone LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(STARSHIP_WITH_GLFW "Enable GLFW adapter declarations/build of GLFW renderer path in gameplay API." OFF)
option(STARSHIP_WITH_SFML "Enable SFML adapter declarations/build of SFML renderer path in gameplay API." OFF)
option(STARSHIP_BUILD_DETERMINISM_TESTS "Build deterministic procedural generation tests." OFF)

add_executable(starbound_clone
    src/main.cpp
    src/gameplay_chunk.cpp
    src/gameplay_chunk_rendering.cpp
    src/surface_tile_adapters.cpp
)

if (STARSHIP_WITH_GLFW)
    target_compile_definitions(starbound_clone PRIVATE STARSHIP_WITH_GLFW)
endif()

if (STARSHIP_WITH_SFML)
    target_compile_definitions(starbound_clone PRIVATE STARSHIP_WITH_SFML)
endif()

if (MSVC)
    target_compile_options(starbound_clone PRIVATE /W4)
else()
    target_compile_options(starbound_clone PRIVATE -Wall -Wextra -pedantic)
endif()

if (STARSHIP_BUILD_DETERMINISM_TESTS)
    add_executable(starbound_determinism_tests
        src/deterministic_generation_tests.cpp
        src/gameplay_chunk.cpp
        src/gameplay_chunk_rendering.cpp
        src/surface_tile_adapters.cpp
    )

    if (STARSHIP_WITH_GLFW)
        target_compile_definitions(starbound_determinism_tests PRIVATE STARSHIP_WITH_GLFW)
    endif()

    if (STARSHIP_WITH_SFML)
        target_compile_definitions(starbound_determinism_tests PRIVATE STARSHIP_WITH_SFML)
    endif()

    if (MSVC)
        target_compile_options(starbound_determinism_tests PRIVATE /W4)
    else()
        target_compile_options(starbound_determinism_tests PRIVATE -Wall -Wextra -pedantic)
    endif()
endif()
