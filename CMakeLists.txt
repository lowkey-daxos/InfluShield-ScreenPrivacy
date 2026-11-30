cmake_minimum_required(VERSION 3.20)
project(InfluShield LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(InfluShield WIN32
    src/main.cpp
    src/core.cpp
    src/detection.cpp
    src/protection.cpp
    src/overlay_render.cpp
    src/ui_common.cpp
    src/ui_tabs.cpp
    src/actions.cpp
)

target_compile_definitions(InfluShield PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN)

if (MSVC)
    target_compile_options(InfluShield PRIVATE /utf-8 /O2 /MT /EHsc)
    # version info + manifest come from src/InfluShield.rc; no second manifest from the linker
    target_sources(InfluShield PRIVATE src/InfluShield.rc)
    target_include_directories(InfluShield PRIVATE ${CMAKE_SOURCE_DIR})
    target_link_options(InfluShield PRIVATE /MANIFEST:NO)
else()
    target_compile_options(InfluShield PRIVATE -O2)
    target_link_options(InfluShield PRIVATE -mwindows -municode -static)
endif()

target_link_libraries(InfluShield PRIVATE user32 gdi32 gdiplus dwmapi comdlg32 shell32)
