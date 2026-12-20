cmake_minimum_required(VERSION 3.10)
project(Pyxora CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(X11 REQUIRED)

add_executable(demo demo.cpp platform_x11.cpp)
target_include_directories(demo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${X11_INCLUDE_DIR})
target_link_libraries(demo PRIVATE ${X11_LIBRARIES})
target_compile_options(demo PRIVATE -Wall -Wextra)
