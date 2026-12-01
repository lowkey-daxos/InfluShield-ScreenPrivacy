cmake_minimum_required(VERSION 3.20)
project(InfluShield LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Four targets from the same sources, in the same layout build.bat produces:
#
#   out/static/InfluShield.exe       out/static/InfluShield-NoGUI.exe     (/MT)
#   out/dynamic/InfluShield.exe      out/dynamic/InfluShield-NoGUI.exe    (/MD)
#
# static  = the C/C++ runtime is linked into the exe
# dynamic = the C/C++ runtime comes from the VC++ redistributable DLLs

# src/core is UI-free and shared. Nothing from src/gui may end up in it.
set(INFLU_CORE
    src/core/core.cpp
    src/core/control.cpp
    src/core/detection.cpp
    src/core/overlay_render.cpp
    src/core/overlay_style.cpp
    src/core/protection.cpp
)

set(INFLU_GUI
    src/gui/main.cpp
    src/gui/window.cpp
    src/gui/ui_common.cpp
    src/gui/ui_tabs.cpp
    src/gui/actions.cpp
)

set(INFLU_NOGUI
    src/nogui/main.cpp
    src/nogui/tray.cpp
)

add_executable(InfluShieldStatic       WIN32 ${INFLU_GUI}   ${INFLU_CORE} src/res/InfluShield.rc)
add_executable(InfluShieldNoGuiStatic  WIN32 ${INFLU_NOGUI} ${INFLU_CORE} src/res/InfluShieldNoGui.rc)
add_executable(InfluShieldDynamic      WIN32 ${INFLU_GUI}   ${INFLU_CORE} src/res/InfluShield.rc)
add_executable(InfluShieldNoGuiDynamic WIN32 ${INFLU_NOGUI} ${INFLU_CORE} src/res/InfluShieldNoGui.rc)

set_target_properties(InfluShieldStatic       PROPERTIES OUTPUT_NAME "InfluShield"       MSVC_RUNTIME_LIBRARY MultiThreaded)
set_target_properties(InfluShieldNoGuiStatic  PROPERTIES OUTPUT_NAME "InfluShield-NoGUI" MSVC_RUNTIME_LIBRARY MultiThreaded)
set_target_properties(InfluShieldDynamic      PROPERTIES OUTPUT_NAME "InfluShield"       MSVC_RUNTIME_LIBRARY MultiThreadedDLL)
set_target_properties(InfluShieldNoGuiDynamic PROPERTIES OUTPUT_NAME "InfluShield-NoGUI" MSVC_RUNTIME_LIBRARY MultiThreadedDLL)

# Multi-config generators would otherwise append /Release and break the layout.
foreach(cfg "" _DEBUG _RELEASE _RELWITHDEBINFO _MINSIZEREL)
    set_target_properties(InfluShieldStatic       PROPERTIES "RUNTIME_OUTPUT_DIRECTORY${cfg}" "${CMAKE_SOURCE_DIR}/out/static")
    set_target_properties(InfluShieldNoGuiStatic  PROPERTIES "RUNTIME_OUTPUT_DIRECTORY${cfg}" "${CMAKE_SOURCE_DIR}/out/static")
    set_target_properties(InfluShieldDynamic      PROPERTIES "RUNTIME_OUTPUT_DIRECTORY${cfg}" "${CMAKE_SOURCE_DIR}/out/dynamic")
    set_target_properties(InfluShieldNoGuiDynamic PROPERTIES "RUNTIME_OUTPUT_DIRECTORY${cfg}" "${CMAKE_SOURCE_DIR}/out/dynamic")
endforeach()

set(INFLU_TARGETS
    InfluShieldStatic InfluShieldNoGuiStatic
    InfluShieldDynamic InfluShieldNoGuiDynamic
)

foreach(tgt ${INFLU_TARGETS})
    target_compile_definitions(${tgt} PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN)
    target_link_libraries(${tgt} PRIVATE user32 gdi32 gdiplus dwmapi comdlg32 shell32)
    if (MSVC)
        target_compile_options(${tgt} PRIVATE /utf-8 /O2 /EHsc)
        # version info + manifest come from the .rc file; no second manifest from the linker
        target_link_options(${tgt} PRIVATE /MANIFEST:NO)
    else()
        target_compile_options(${tgt} PRIVATE -O2)
        target_link_options(${tgt} PRIVATE -mwindows -municode)
    endif()
endforeach()

target_include_directories(InfluShieldStatic       PRIVATE src src/core src/gui   src/res)
target_include_directories(InfluShieldDynamic      PRIVATE src src/core src/gui   src/res)
target_include_directories(InfluShieldNoGuiStatic  PRIVATE src src/core src/nogui src/res)
target_include_directories(InfluShieldNoGuiDynamic PRIVATE src src/core src/nogui src/res)

# MinGW has no MSVC_RUNTIME_LIBRARY property, so the static flavour is spelled out.
if (NOT MSVC)
    target_link_options(InfluShieldStatic      PRIVATE -static -static-libgcc -static-libstdc++)
    target_link_options(InfluShieldNoGuiStatic PRIVATE -static -static-libgcc -static-libstdc++)
endif()
