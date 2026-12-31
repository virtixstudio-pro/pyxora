cmake_minimum_required(VERSION 3.10)
project(Pyxora CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(X11 REQUIRED)

set(PYXORA_IMGUI_SOURCES
  pyxora_imgui.cpp
  third_party/imgui/imgui.cpp
  third_party/imgui/imgui_draw.cpp
  third_party/imgui/imgui_tables.cpp
  third_party/imgui/imgui_widgets.cpp)

function(pyxora_app name source)
  add_executable(${name} ${source} platform_x11.cpp)
  target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${X11_INCLUDE_DIR})
  target_link_libraries(${name} PRIVATE ${X11_LIBRARIES})
  target_compile_options(${name} PRIVATE -Wall -Wextra)
endfunction()

pyxora_app(demo demo.cpp)
pyxora_app(ui_demo ui_demo.cpp)
pyxora_app(editor editor.cpp)
add_executable(gpxgame gpxgame.cpp platform_x11.cpp ${PYXORA_IMGUI_SOURCES})
target_include_directories(gpxgame PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${X11_INCLUDE_DIR})
target_link_libraries(gpxgame PRIVATE ${X11_LIBRARIES})
target_compile_options(gpxgame PRIVATE -Wall -Wextra)
pyxora_app(platformer examples/platformer.cpp)
pyxora_app(shooter examples/shooter.cpp)
pyxora_app(puzzle examples/puzzle.cpp)
pyxora_app(adventure examples/adventure.cpp)
pyxora_app(breakout examples/breakout.cpp)
pyxora_app(player player.cpp)

foreach(name platformer shooter puzzle adventure breakout)
  add_custom_command(TARGET ${name} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/assets $<TARGET_FILE_DIR:${name}>/assets)
endforeach()

enable_testing()
add_executable(test_phase1 tests/test_phase1.cpp)
target_include_directories(test_phase1 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(test_phase1 PRIVATE -Wall -Wextra)
add_test(NAME phase1 COMMAND test_phase1)

add_executable(test_phase2 tests/test_phase2.cpp)
target_include_directories(test_phase2 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(test_phase2 PRIVATE PYXORA_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(test_phase2 PRIVATE -Wall -Wextra)
add_test(NAME phase2 COMMAND test_phase2)

add_executable(test_export tests/test_export.cpp)
target_include_directories(test_export PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(test_export PRIVATE -Wall -Wextra)
add_test(NAME export COMMAND test_export)

add_executable(test_phase4 tests/test_phase4.cpp)
target_include_directories(test_phase4 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(test_phase4 PRIVATE PYXORA_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(test_phase4 PRIVATE -Wall -Wextra)
add_test(NAME phase4 COMMAND test_phase4)

add_executable(test_phase5 tests/test_phase5.cpp)
target_include_directories(test_phase5 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(test_phase5 PRIVATE -Wall -Wextra)
add_test(NAME phase5 COMMAND test_phase5)

add_executable(test_phase6 tests/test_phase6.cpp)
target_include_directories(test_phase6 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(test_phase6 PRIVATE -Wall -Wextra)
add_test(NAME phase6 COMMAND test_phase6)

add_executable(test_phase7 tests/test_phase7.cpp)
target_include_directories(test_phase7 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(test_phase7 PRIVATE PYXORA_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(test_phase7 PRIVATE -Wall -Wextra)
add_test(NAME phase7 COMMAND test_phase7)

add_executable(gpxc tools/gpxc.cpp)
target_include_directories(gpxc PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(gpxc PRIVATE -Wall -Wextra)

add_executable(test_gpxc tests/test_gpxc.cpp)
target_include_directories(test_gpxc PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(test_gpxc PRIVATE -Wall -Wextra)
add_test(NAME gpxc COMMAND test_gpxc)

add_executable(test_gpxg_v3 tests/test_gpxg_v3.cpp)
target_include_directories(test_gpxg_v3 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(test_gpxg_v3 PRIVATE -Wall -Wextra)
add_test(NAME gpxg_v3 COMMAND test_gpxg_v3)

add_executable(test_shooter3d tests/test_shooter3d.cpp)
target_include_directories(test_shooter3d PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(test_shooter3d PRIVATE -Wall -Wextra)
add_test(NAME shooter3d COMMAND test_shooter3d)

add_executable(test_telemetry tests/test_telemetry.cpp)
target_include_directories(test_telemetry PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(test_telemetry PRIVATE -Wall -Wextra)
add_test(NAME telemetry COMMAND test_telemetry)
