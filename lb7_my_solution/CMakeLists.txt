cmake_minimum_required(VERSION 3.20)
project(LB7_26 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(PNG REQUIRED)
find_package(Threads REQUIRED)

add_executable(main main.cpp ImageChanger.cpp)
target_link_libraries(main PRIVATE PNG::PNG Threads::Threads)
