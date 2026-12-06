cmake_minimum_required(VERSION 3.20)
project(SpaceBreaker VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(SpaceBreaker WIN32
    src/main.cpp
    src/audio.cpp
    src/renderer.cpp
    src/game.cpp
)

target_include_directories(SpaceBreaker PRIVATE src)

if(MSVC)
    target_compile_options(SpaceBreaker PRIVATE /W4 /permissive- /EHsc)
    target_compile_definitions(SpaceBreaker PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

target_link_libraries(SpaceBreaker PRIVATE
    d2d1
    dwrite
    winmm
    user32
    gdi32
)
