cmake_minimum_required(VERSION 3.20)
project(PortalCulling LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(PortalCulling WIN32
    src/main.cpp
)

target_link_libraries(PortalCulling PRIVATE
    opengl32
    glu32
    gdi32
    user32
)
