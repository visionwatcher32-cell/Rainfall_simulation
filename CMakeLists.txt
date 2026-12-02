cmake_minimum_required(VERSION 3.16)

project(RainfallRainbow LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(OpenGL REQUIRED)
find_package(FreeGLUT REQUIRED CONFIG)

add_executable(rainfall_rainbow main.cpp)
target_link_libraries(rainfall_rainbow PRIVATE OpenGL::GL OpenGL::GLU FreeGLUT::freeglut)
