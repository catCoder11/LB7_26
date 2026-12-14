cmake_minimum_required(VERSION 3.16)

project(image_editor LANGUAGES CXX)

# C++17, без расширения GNU
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Release по умолчанию, если режим сборки не указан
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

find_package(PNG REQUIRED)
find_package(Threads REQUIRED)

add_executable(main main.cpp PngWriter.cpp)

target_link_libraries(main PRIVATE PNG::PNG Threads::Threads)
