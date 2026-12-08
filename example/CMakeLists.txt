cmake_minimum_required(VERSION 3.20)
project(blossom_example CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(IMGUI_DIR "" CACHE PATH "Dear ImGui source tree")

if(NOT EXISTS "${IMGUI_DIR}/imgui.h")
  message(FATAL_ERROR "Pass -DIMGUI_DIR=<path to a Dear ImGui source tree>")
endif()

add_executable(blossom_example WIN32
  main.cpp
  ../menu/menu.cpp
  ${IMGUI_DIR}/imgui.cpp
  ${IMGUI_DIR}/imgui_draw.cpp
  ${IMGUI_DIR}/imgui_tables.cpp
  ${IMGUI_DIR}/imgui_widgets.cpp
  ${IMGUI_DIR}/backends/imgui_impl_win32.cpp
  ${IMGUI_DIR}/backends/imgui_impl_dx11.cpp)
target_include_directories(blossom_example PRIVATE ${IMGUI_DIR} ${IMGUI_DIR}/backends)
target_link_libraries(blossom_example PRIVATE d3d11 dxgi dwmapi windowscodecs ole32)
if(MSVC)
  target_compile_options(blossom_example PRIVATE /W4 /permissive- /utf-8)
endif()
