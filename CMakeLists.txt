cmake_minimum_required(VERSION 3.20)
project(CenterDot VERSION 1.1.0 LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "Center Dot requires Windows.")
endif()
enable_language(RC)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_compile_definitions(UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
add_compile_options(
    "$<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/W4>"
    "$<$<COMPILE_LANG_AND_ID:CXX,GNU,Clang>:-Wall;-Wextra;-Wpedantic>"
)

add_library(centerdot_settings STATIC src/settings.cpp)
target_include_directories(centerdot_settings PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")

add_executable(CenterDot WIN32
    src/main.cpp
    src/overlay.cpp
    src/settings_dialog.cpp
    src/centerdot.rc
)
set_property(SOURCE src/centerdot.rc PROPERTY OBJECT_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/centerdot.ico;${CMAKE_CURRENT_SOURCE_DIR}/src/centerdot.manifest"
)
target_compile_definitions(CenterDot PRIVATE "CENTER_DOT_VERSION=L\"${PROJECT_VERSION}\"")
target_link_libraries(CenterDot PRIVATE centerdot_settings user32 gdi32 shell32 comctl32 comdlg32)
if(MINGW)
    target_link_options(CenterDot PRIVATE -municode -static)
elseif(MSVC)
    # The resource file already embeds the application manifest.
    target_link_options(CenterDot PRIVATE /MANIFEST:NO)
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(centerdot_settings_test tests/settings_test.cpp)
    target_link_libraries(centerdot_settings_test PRIVATE centerdot_settings)
    if(MINGW)
        target_link_options(centerdot_settings_test PRIVATE -static)
    endif()
    add_test(NAME portable_settings COMMAND centerdot_settings_test)
endif()
