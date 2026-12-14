cmake_minimum_required(VERSION 3.10)
project(BMPProcessor LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(generate_bmps generate_bmps.cpp)

option(BUILD_PROCESSOR "Собрать программу обработки BMP с libpng" ON)
if(NOT BUILD_PROCESSOR)
    return()
endif()

# Поиск библиотеки libpng
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBPNG REQUIRED libpng)

add_executable(bmp_processor main.cpp PngWriter.cpp)

target_include_directories(bmp_processor PRIVATE ${LIBPNG_INCLUDE_DIRS})
target_link_libraries(bmp_processor PRIVATE ${LIBPNG_LIBRARIES})
target_compile_options(bmp_processor PRIVATE ${LIBPNG_CFLAGS_OTHER})
